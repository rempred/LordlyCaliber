"""Standard-library client for the portable Lordly Caliber CLI.

Import Client in an agent's own script, or run this file with --help.
Commands travel through a UTF-8 file, never through shell interpolation.
"""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


class CliError(RuntimeError):
    """A failed invocation, with any structured report retained as .report."""

    def __init__(self, message, report=None, returncode=None):
        super().__init__(message)
        self.report = report
        self.returncode = returncode


class Client:
    def __init__(self, cli, rom=None, project=None, timeout=300):
        self.cli = Path(cli).resolve(strict=True)
        self.rom = Path(rom).resolve(strict=True) if rom else None
        self.project = Path(project).resolve(strict=True) if project else None
        self.timeout = timeout

    def request(self, commands, *, save_project=None, output=None, report=None,
                build_dir=None, build_plan=False, extra_args=()):
        """Return the complete report. Command values live under ['results'].

        A single operation is still a list: request([{'op': 'domains'}]).
        CLI errors raise CliError, retaining a structured error report if present.
        Additional native CLI flags may be passed as separate extra_args strings.
        """
        if not isinstance(commands, list) or any(not isinstance(op, dict) for op in commands):
            raise TypeError("commands must be a list of operation dictionaries")
        if isinstance(extra_args, str):
            raise TypeError("extra_args must be separate argument strings, not shell text")
        with tempfile.TemporaryDirectory(prefix="lordly-client-") as temporary:
            folder = Path(temporary)
            command_path = folder / "commands.json"
            report_path = Path(report).resolve() if report else folder / "report.json"
            command_path.write_text(json.dumps(commands, ensure_ascii=False), encoding="utf-8")
            # Remove ambiguity about whether an old report belongs to this run.
            # Existing user reports are kept until the CLI replaces them.
            old_report = report_path.read_bytes() if report_path.exists() else None
            args = [str(self.cli)]
            for flag, value in (("--rom", self.rom), ("--project", self.project),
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
                    raise CliError(f"CLI did not return JSON (exit {proc.returncode}): {stderr}",
                                   returncode=proc.returncode) from error
            if proc.returncode:
                raise CliError(stderr or f"CLI exited with code {proc.returncode}",
                               result, proc.returncode)
            if not isinstance(result, dict):
                raise CliError("CLI returned no report object", result, proc.returncode)
            return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", required=True, type=Path)
    parser.add_argument("--rom", type=Path)
    parser.add_argument("--project", type=Path)
    parser.add_argument("--commands", required=True, type=Path)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--save-project", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--build-plan", action="store_true")
    options = parser.parse_args()
    commands = json.loads(options.commands.read_text(encoding="utf-8-sig"))
    try:
        result = Client(options.cli, options.rom, options.project).request(
            commands, report=options.report, save_project=options.save_project,
            output=options.output, build_dir=options.build_dir, build_plan=options.build_plan)
    except CliError as error:
        parser.exit(1, f"{error}\nReport: {options.report.resolve()}\n")
    print(json.dumps({"report": str(options.report.resolve()),
                      "resultCount": len(result.get("results", []))}))


if __name__ == "__main__":
    main()
