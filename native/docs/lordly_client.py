"""Standard-library client for the portable Lordly Caliber CLI.

Import Client in an agent's own script, or run this file with --help.
Commands travel through a UTF-8 file, never through shell interpolation.
"""
import argparse
from collections import deque
import json
from pathlib import Path
from queue import Empty, Queue
import subprocess
import tempfile
from threading import Thread


class CliError(RuntimeError):
    """A failed invocation, with any structured report retained as .report."""

    def __init__(self, message, report=None, returncode=None):
        super().__init__(message)
        self.report = report
        self.returncode = returncode


class WorkspaceSession:
    """Interactive JSON-Lines session for `LordlyCaliber-cli --workspace -`."""

    def __init__(self, cli, rom, project=None, settings_dir=None, tools=None, library=None,
                 timeout=300):
        args = [str(cli), "--rom", str(rom), "--workspace", "-"]
        if project is not None:
            args.extend(["--project", str(project)])
        if settings_dir is not None:
            args.extend(["--settings-dir", str(settings_dir)])
        if tools is not None:
            args.extend(["--tools", str(tools)])
        if library is not None:
            args.extend(["--library", str(library)])
        self._timeout = timeout
        self._errors = deque(maxlen=32)
        self._requests = Queue()
        self._responses = Queue()
        self._proc = subprocess.Popen(
            args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            text=True, encoding="utf-8", errors="replace", bufsize=1,
        )
        self._stderr = Thread(target=self._drain_errors, daemon=True)
        self._worker = Thread(target=self._exchange, daemon=True)
        self._stderr.start()
        self._worker.start()
        try:
            self.ready = self._receive("startup")
        except BaseException:
            self.close()
            raise

    def _drain_errors(self):
        # Bound even a diagnostic stream with no newlines.
        with self._proc.stderr as stream:
            for chunk in iter(lambda: stream.readline(4096), ""):
                self._errors.append(chunk)

    def _exchange(self):
        # Keep both the pipe write and the reply read inside the request deadline.
        try:
            with self._proc.stdin as writer, self._proc.stdout as reader:
                while line := reader.readline():
                    self._responses.put(line)
                    request = self._requests.get()
                    if request is None:
                        return
                    writer.write(request)
                    writer.flush()
        except OSError as error:
            self._errors.append(str(error))
        finally:
            self._responses.put(None)

    def _receive(self, operation):
        try:
            line = self._responses.get(timeout=self._timeout)
        except Empty as error:
            # A late reply cannot safely be paired with the next request.
            self._proc.kill()
            self.close()
            detail = "".join(self._errors).strip()
            raise CliError(f"Workspace {operation} timed out after {self._timeout} seconds"
                           + (f": {detail}" if detail else "")) from error
        if line is None:
            self.close()
            rc = self._proc.returncode
            detail = "".join(self._errors).strip()
            raise CliError(detail or f"Workspace closed during {operation} (code {rc})",
                           returncode=rc)
        return json.loads(line.lstrip("\ufeff"))

    def send(self, command, *, check=True):
        if not isinstance(command, dict):
            raise TypeError("workspace command must be a dict")
        if self._proc.poll() is not None:
            raise CliError("Workspace is closed", returncode=self._proc.returncode)
        self._requests.put(json.dumps(command, ensure_ascii=False) + "\n")
        reply = self._receive(command.get("op", "request"))
        if check and not reply.get("ok", False):
            raise CliError(reply.get("error", "Workspace command failed"), report=reply)
        return reply

    def close(self):
        self._requests.put(None)
        try:
            self._proc.wait(timeout=self._timeout)
        except subprocess.TimeoutExpired:
            self._proc.kill()
            self._proc.wait()
        self._worker.join(timeout=1)
        self._stderr.join(timeout=1)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()


class Client:
    def __init__(self, cli, rom=None, project=None, timeout=300, library=None, tools=None):
        self.cli = Path(cli).resolve(strict=True)
        self.rom = Path(rom).resolve(strict=True) if rom else None
        self.project = Path(project).resolve() if project else None
        self.library = Path(library).resolve(strict=True) if library else None
        self.tools = Path(tools).resolve(strict=True) if tools else None
        self.timeout = timeout

    def _run_flag(self, *flags, parse_json=False):
        args = [str(self.cli)]
        if self.library is not None and any(
                flag in flags for flag in ("--guide", "--systems", "--system", "--extract-sources")):
            args.extend(["--library", str(self.library)])
        args.extend(map(str, flags))
        proc = subprocess.run(
            args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=self.timeout, check=False
        )
        stdout = proc.stdout.decode("utf-8-sig", errors="replace")
        stderr = proc.stderr.decode("utf-8-sig", errors="replace").strip()
        if proc.returncode:
            raise CliError(stderr or stdout.strip() or f"CLI exited with code {proc.returncode}",
                           returncode=proc.returncode)
        return json.loads(stdout) if parse_json else stdout

    def capabilities(self):
        return self._run_flag("--capabilities", parse_json=True)

    def schema(self, operation=None):
        if operation:
            return self._run_flag("--schema-op", operation, parse_json=True)
        return self._run_flag("--schema", parse_json=True)

    def guide(self):
        return self._run_flag("--guide", parse_json=False)

    def systems(self):
        return self._run_flag("--systems", parse_json=False)

    def system(self, topic):
        return self._run_flag("--system", topic, parse_json=False)

    def extract_sources(self, destination):
        if self.rom is None:
            raise ValueError("Client.rom is required for extract_sources()")
        args = ["--rom", self.rom, "--extract-sources", Path(destination)]
        return self._run_flag(*args, parse_json=True)

    def workspace(self, *, settings_dir=None):
        if self.rom is None:
            raise ValueError("Client.rom is required for workspace()")
        return WorkspaceSession(
            self.cli, self.rom, project=self.project, settings_dir=settings_dir,
            tools=self.tools, library=self.library, timeout=self.timeout
        )

    def read_batch(self, commands, *, report=None, extra_args=()):
        """Run independent read operations (`--read-batch`) and return `report['results']`."""
        extra = ["--read-batch", *map(str, extra_args)]
        return self.request(commands, report=report, extra_args=extra)["results"]

    def request(self, commands, *, save_project=None, output=None, report=None,
                build_dir=None, build_plan=False, remember_saved_project=False, extra_args=()):
        """Return the complete report. Command values live under ['results'].

        A single operation is still a list: request([{'op': 'domains'}]).
        CLI errors raise CliError, retaining a structured error report if present.
        """
        if not isinstance(commands, list) or any(not isinstance(op, dict) for op in commands):
            raise TypeError("commands must be a list of operation dictionaries")
        if isinstance(extra_args, str):
            raise TypeError("extra_args must be separate argument strings, not shell text")
        if self.rom is None:
            raise ValueError(
                "Client.rom is required for request(). Pass a clean ROM path to Client(cli, rom), "
                "or use capabilities(), schema(), guide(), systems(), or system(topic) without a ROM."
            )
        with tempfile.TemporaryDirectory(prefix="lordly-client-") as temporary:
            folder = Path(temporary)
            command_path = folder / "commands.json"
            report_path = Path(report).resolve() if report else folder / "report.json"
            command_path.write_text(json.dumps(commands, ensure_ascii=False), encoding="utf-8")
            old_report = report_path.read_bytes() if report_path.exists() else None
            args = [str(self.cli)]
            for flag, value in (("--rom", self.rom), ("--project", self.project),
                                ("--library", self.library), ("--tools", self.tools),
                                ("--commands", command_path), ("--report", report_path),
                                ("--save-project", save_project), ("--output", output),
                                ("--build-dir", build_dir)):
                if value is not None:
                    args.extend([flag, str(value)])
            args.append("--report-only")
            if build_plan:
                args.append("--build-plan")
            args.extend(map(str, extra_args))
            stdout_path = folder / "stdout.json"
            try:
                with stdout_path.open("wb") as stdout:
                    proc = subprocess.run(args, stdout=stdout, stderr=subprocess.PIPE,
                                          timeout=self.timeout, check=False)
            except subprocess.TimeoutExpired as error:
                raise CliError(f"CLI exceeded {self.timeout} seconds; check partial outputs") from error
            stderr = proc.stderr.decode("utf-8-sig", errors="replace").strip()
            payload = report_path.read_bytes() if report_path.exists() else b""
            if proc.returncode and payload == old_report:
                payload = b""
            if not payload:
                payload = stdout_path.read_bytes()
            result = None
            if payload:
                try:
                    result = json.loads(payload.decode("utf-8-sig"))
                except (ValueError, UnicodeError) as error:
                    if proc.returncode:
                        raise CliError(stderr or f"CLI exited with code {proc.returncode}",
                                       returncode=proc.returncode) from error
                    raise CliError(f"CLI did not return JSON (exit {proc.returncode}): {stderr}",
                                   returncode=proc.returncode) from error
            if proc.returncode:
                raise CliError(stderr or f"CLI exited with code {proc.returncode}",
                               result, proc.returncode)
            if not isinstance(result, dict):
                raise CliError("CLI returned no report object", result, proc.returncode)
            if save_project is not None and remember_saved_project:
                self.project = Path(save_project).resolve()
            return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", required=True, type=Path)
    parser.add_argument("--rom", required=True, type=Path)
    parser.add_argument("--project", type=Path)
    parser.add_argument("--commands", required=True, type=Path)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--save-project", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--build-plan", action="store_true")
    parser.add_argument("--read-batch", action="store_true")
    options = parser.parse_args()
    commands = json.loads(options.commands.read_text(encoding="utf-8-sig"))
    extra = ("--read-batch",) if options.read_batch else ()
    had_old = options.report.exists()
    old_bytes = options.report.read_bytes() if had_old else None
    try:
        result = Client(options.cli, options.rom, options.project).request(
            commands, report=options.report, save_project=options.save_project,
            output=options.output, build_dir=options.build_dir, build_plan=options.build_plan,
            extra_args=extra)
    except CliError as error:
        wrote_new = options.report.exists() and (not had_old or options.report.read_bytes() != old_bytes)
        suffix = f"\nReport: {options.report.resolve()}\n" if wrote_new else "\n"
        parser.exit(1, f"{error}{suffix}")
    print(json.dumps({"report": str(options.report.resolve()),
                      "resultCount": len(result.get("results", []))}))


if __name__ == "__main__":
    main()
