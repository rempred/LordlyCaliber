#include "app/cli.h"
#include "engine/rom.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>
#include <QVector>

namespace lordly::cli {
namespace {
struct MarkdownSection {
    int level = 0;
    QString title;
    int startLine = 0; // 1-based inclusive
    int endLine = 0;   // 1-based inclusive
};

struct ParsedMarkdown {
    QString docTitle;
    QStringList lines;
    QVector<MarkdownSection> sections;
};

ParsedMarkdown parseMarkdownDoc(const QString &text) {
    ParsedMarkdown out;
    QString normalized = text;
    normalized.replace("\r\n", "\n");
    normalized.replace('\r', '\n');
    out.lines = normalized.split('\n');
    if (!out.lines.isEmpty() && out.lines.last().isEmpty())
        out.lines.removeLast();

    struct RawHeading {
        int level = 0;
        QString title;
        int line = 0; // 1-based
    };
    QVector<RawHeading> allHeadings;
    bool inFence = false;
    QChar fenceChar;
    int fenceLen = 0;

    for (int i = 0; i < out.lines.size(); ++i) {
        const QString &line = out.lines[i];
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith("```") || trimmed.startsWith("~~~")) {
            const QChar ch = trimmed[0];
            int count = 0;
            while (count < trimmed.size() && trimmed[count] == ch)
                ++count;
            if (!inFence) {
                inFence = true;
                fenceChar = ch;
                fenceLen = count;
            } else if (ch == fenceChar && count >= fenceLen) {
                inFence = false;
            }
            continue;
        }
        if (inFence)
            continue;
        int level = 0;
        while (level < line.size() && level < 4 && line[level] == '#')
            ++level;
        if (level >= 1 && level <= 3 && level < line.size() && line[level] == ' ') {
            const QString title = line.mid(level + 1).trimmed();
            if (level == 1 && out.docTitle.isEmpty())
                out.docTitle = title;
            allHeadings.push_back({level, title, i + 1});
        }
    }

    const int totalLines = out.lines.size();
    for (int i = 0; i < allHeadings.size(); ++i) {
        const auto &h = allHeadings[i];
        if (h.level < 2)
            continue;
        int endLine = totalLines;
        for (int j = i + 1; j < allHeadings.size(); ++j) {
            if (allHeadings[j].level <= h.level) {
                endLine = allHeadings[j].line - 1;
                break;
            }
        }
        while (endLine > h.line && out.lines[endLine - 1].trimmed().isEmpty())
            --endLine;
        out.sections.push_back({h.level, h.title, h.line, endLine});
    }
    return out;
}

QString formatMarkdownToc(const QString &fallbackTitle, const QString &text) {
    const auto doc = parseMarkdownDoc(text);
    const QString title = doc.docTitle.isEmpty() ? fallbackTitle : doc.docTitle;
    QString out;
    out += QString("# %1 (%2 lines)\n").arg(title).arg(doc.lines.size());
    if (doc.sections.isEmpty()) {
        out += "No ## or ### sections found.\n";
        return out;
    }
    out += "Use --section \"<heading>\" to print a matching section.\n\n";
    for (const auto &sec : doc.sections) {
        const QString indent = sec.level == 3 ? "  " : "";
        out += QString("%1- [L%2-L%3] %4\n")
                   .arg(indent)
                   .arg(sec.startLine)
                   .arg(sec.endLine)
                   .arg(sec.title);
    }
    return out;
}

QString extractMarkdownSection(const QString &text, const QString &query) {
    const QString needle = query.trimmed();
    if (needle.isEmpty())
        throw lordly::Error("--section requires a non-empty heading query.");
    const auto doc = parseMarkdownDoc(text);
    QVector<MarkdownSection> matched;
    for (const auto &sec : doc.sections) {
        if (!sec.title.contains(needle, Qt::CaseInsensitive))
            continue;
        bool coveredByParent = false;
        for (const auto &prev : matched) {
            if (sec.startLine >= prev.startLine && sec.endLine <= prev.endLine) {
                coveredByParent = true;
                break;
            }
        }
        if (!coveredByParent)
            matched.push_back(sec);
    }
    if (matched.isEmpty()) {
        QStringList headings;
        for (const auto &sec : doc.sections)
            headings << sec.title;
        throw lordly::Error(
            QString("No section heading matches \"%1\". Available sections: %2")
                .arg(needle, headings.isEmpty() ? QString("(none)") : headings.join("; ")));
    }
    QStringList blocks;
    for (const auto &sec : matched) {
        QStringList slice;
        for (int line = sec.startLine; line <= sec.endLine; ++line)
            slice << doc.lines[line - 1];
        blocks << slice.join('\n');
    }
    return blocks.join("\n\n") + '\n';
}
} // namespace

bool showGuide(const QCommandLineParser &parser, const QDir &root,
               const QString &libraryVersionWarning) {
    if (parser.isSet("toc") && parser.isSet("section"))
        throw lordly::Error("Use --toc or --section, not both.");
    if ((parser.isSet("toc") || parser.isSet("section")) && !parser.isSet("guide") &&
        !parser.isSet("systems") && !parser.isSet("system"))
        throw lordly::Error("--toc and --section require --guide, --systems, or --system TOPIC.");
    if (parser.isSet("guide") || parser.isSet("systems") || parser.isSet("system")) {
        if (!libraryVersionWarning.isEmpty())
            QTextStream(stderr) << "Warning: " << libraryVersionWarning << '\n';
        const QString refDir = QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
        QString filename = parser.isSet("systems") ? "game-systems.md" : "agent-cli.md";
        if (parser.isSet("system")) {
            const auto topic = parser.value("system");
            static const QRegularExpression topicId("\\A[a-z0-9]+(?:-[a-z0-9]+)*\\z");
            if (!topicId.match(topic).hasMatch())
                throw lordly::Error(
                    "Use a topic ID from --systems, for example status-effects or workflows.");
            const QStringList candidates{
                topic + ".md",
                "mechanics-" + topic + ".md",
                "agent-" + topic + ".md",
            };
            filename.clear();
            for (const auto &cand : candidates) {
                if (QFileInfo::exists(root.filePath(refDir + "/" + cand))) {
                    filename = cand;
                    break;
                }
            }
            if (filename.isEmpty())
                throw lordly::Error("No packaged guide for " + topic +
                                    ". See --systems for topic IDs.");
        }
        QFile guide(root.filePath(refDir + "/" + filename));
        if (!guide.open(QIODevice::ReadOnly))
            throw lordly::Error("Cannot read packaged reference/" + filename);
        const QString content = QString::fromUtf8(guide.readAll());
        if (parser.isSet("toc"))
            QTextStream(stdout) << formatMarkdownToc(filename, content);
        else if (parser.isSet("section"))
            QTextStream(stdout) << extractMarkdownSection(content, parser.value("section"));
        else
            QTextStream(stdout) << content;
        return true;
    }
    return false;
}
} // namespace lordly::cli
