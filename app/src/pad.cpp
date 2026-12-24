#include "pad.hpp"
#include <QClipboard>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCursor>
#include <thickmarks/markdown.hpp>
namespace thickmarks {
namespace {
QString qs(const std::string& s) {
    return QString::fromStdString(s);
}
class Highlight : public QSyntaxHighlighter {
    bool dark;

  public:
    Highlight(QTextDocument* doc, bool dark) : QSyntaxHighlighter(doc), dark(dark) {}
    void highlightBlock(const QString& text) override {
        static QRegularExpression name(R"(^\s*[a-zA-Z_]\w*(?=\s*=))"),
            numbers(R"(\b\d+(?:\.\d+)?)");
        auto match = name.match(text);
        if (match.hasMatch())
            setFormat(0, match.capturedLength(), QColor(dark ? "#94C9FF" : "#235C8A"));
        auto matches = numbers.globalMatch(text);
        while (matches.hasNext()) {
            auto m = matches.next();
            setFormat(m.capturedStart(), m.capturedLength(), QColor(dark ? "#FFCE96" : "#934218"));
        }
        auto hash = text.indexOf('#');
        if (hash >= 0)
            setFormat(hash, text.size() - hash, QColor(dark ? "#9DBEA7" : "#486D55"));
    }
};
QString label(std::string id) {
    if (id == "in")
        return "Fractional in";
    if (id == "decimal-in")
        return "Decimal in";
    if (id == "ft-in")
        return "ft-in";
    if (id == "bf")
        return "Board ft";
    return qs(unit(id)->symbol);
}
} // namespace
void Pad::exportFile(QUrl url) {
    if (pending || lines.empty()) {
        emit files.failed("Wait for calculations to finish before exporting.");
        return;
    }
    try {
        auto content = markdown(lines, {precision, rounding, active, selected});
        files.writeExport(url, QByteArray::fromStdString(content));
    } catch (const std::exception& e) {
        emit files.failed(e.what());
    }
}
Pad::Pad(QString directory) : files(directory), hotkeys(directory), worker(new QObject) {
    connect(&files, &Documents::loaded, this, [this] {
        selected.clear();
        inspect();
    });
    worker->moveToThread(&thread);
    connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
    thread.start();
}
Pad::~Pad() {
    ++revision;
    thread.quit();
    thread.wait();
}
QString Pad::mono() const {
    for (auto name : {"Cascadia Mono", "Consolas", "Menlo", "DejaVu Sans Mono"})
        if (QFontDatabase::hasFamily(name))
            return name;
    return QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
}
void Pad::attach(QQuickTextDocument* doc, bool dark) {
    document = doc;
    auto d = doc->textDocument();
    delete d->findChild<QSyntaxHighlighter*>();
    new Highlight(d, dark);
}
int Pad::rowAt(int position) const {
    return document ? document->textDocument()->findBlock(position).blockNumber() : 0;
}
QVariantList Pad::variablesBefore(int position) const {
    if (pending || !document)
        return {};
    // Walk backwards so a broken reassignment shadows all older definitions.
    QSet<QString> seen;
    QVariantList result;
    for (int i = std::min(rowAt(position), int(lines.size())) - 1; i >= 0; --i) {
        auto& line = lines[i];
        if (line.name.empty())
            continue;
        auto name = qs(line.name);
        if (seen.contains(name))
            continue;
        seen.insert(name);
        if (line.result && line.result->has_value())
            result.append(QVariantMap{{"name", name}, {"value", displayed[i].toMap()["result"]}});
    }
    if (files.grid.isProject())
        for (auto& [name, q] : files.grid.book.variables({}))
            result.append(QVariantMap{{"name", qs(name)}, {"value", qs(format(q))}});
    return result;
}
int Pad::insertVariable(int start, int end, const QString& name) {
    if (!document || pending || start < 0 || end < start ||
        end >= document->textDocument()->characterCount())
        return -1;
    QTextCursor cursor(document->textDocument());
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    // Complete a matching prefix without removing unrelated text.
    if (start == end) {
        const auto before = cursor.block().text().left(cursor.positionInBlock());
        static QRegularExpression prefix("([a-zA-Z_][a-zA-Z_0-9]*)$");
        auto typed = prefix.match(before).captured(1);
        if (!typed.isEmpty() && name.startsWith(typed))
            cursor.setPosition(start - typed.size(), QTextCursor::KeepAnchor);
    }
    cursor.beginEditBlock();
    cursor.insertText(name);
    cursor.endEditBlock();
    return cursor.position();
}
void Pad::edit(QString source) {
    auto version = ++revision;
    if (!pending) {
        pending = true;
        emit busyChanged();
    }
    auto inputs =
        files.grid.isProject() ? files.grid.book.variables(source.toStdString()) : Variables{};
    QMetaObject::invokeMethod(worker, [this, version, inputs = std::move(inputs),
                                       source = std::move(source)]() {
        auto cancelled = [&] { return version != revision.load(); };
        if (cancelled())
            return;
        auto bytes = Documents::validate(source.toUtf8());
        if (!bytes) {
            QMetaObject::invokeMethod(this, [this, version, message = bytes.error()] {
                if (version != revision)
                    return;
                pending = false;
                displayed.clear();
                lines.clear();
                selected.clear();
                info = {{"error", message}};
                emit updated();
                emit detailChanged();
                emit busyChanged();
            });
            return;
        }
        if (cancelled() ||
            !pad.update(std::string_view(bytes->constData(), bytes->size()), cancelled, inputs))
            return;
        QVariantList rows;
        int pos = 0;
        for (auto& l : pad.lines()) {
            if (cancelled())
                return;
            QString result;
            bool error = false;
            if (l.result) {
                auto& r = *l.result;
                if (!r) {
                    error = true;
                    result = QString("Col %1 · ")
                                 .arg(QString::fromUtf8(l.source.data(),
                                                        std::min(l.source.size(), r.error().offset))
                                          .size() +
                                      1) +
                             qs(r.error().message);
                } else {
                    try {
                        result = (r->value.exact() ? "" : "≈ ") + qs(format(*r));
                    } catch (const std::exception& e) {
                        error = true;
                        result = e.what();
                    }
                }
            }
            rows.append(QVariantMap{{"pos", pos}, {"result", result}, {"error", error}});
            pos += qs(l.source).size() + 1;
        }
        QMetaObject::invokeMethod(
            this, [this, version, rows = std::move(rows), next = pad.lines()]() mutable {
                if (version != revision)
                    return;
                pending = false;
                // An override belongs to the expression, never to the row number alone.
                if (active < 0 || active >= int(lines.size()) || active >= int(next.size()) ||
                    lines[active].source != next[active].source)
                    selected.clear();
                lines = std::move(next);
                displayed = std::move(rows);
                emit updated();
                inspect();
                emit busyChanged();
            });
    });
}
void Pad::select(int line) {
    if (line == active)
        return;
    active = line;
    selected.clear();
    inspect();
}
void Pad::convert(QString id) {
    selected = id.toStdString();
    inspect();
}
void Pad::settings(int d, int mode) {
    precision = d;
    rounding = Rounding(mode);
    inspect();
}
void Pad::copy(QString text) {
    QGuiApplication::clipboard()->setText(text);
}
void Pad::inspect() {
    info.clear();
    if (active >= 0 && active < int(lines.size()) && lines[active].result) {
        auto& r = *lines[active].result;
        if (!r)
            info["error"] = displayed[active].toMap()["result"];
        else
            try {
                auto& q = *r;
                QVariantList buttons;
                auto ids = conversions(q.dim);
                if (std::find(ids.begin(), ids.end(), selected) == ids.end())
                    selected.clear();
                for (auto& id : ids)
                    buttons.append(QVariantMap{{"id", qs(id)}, {"label", label(id)}});
                auto id = selected.empty() ? q.preferred : selected;
                info = {{"value", qs(format(q, id))},
                        {"exact", bool(q.value.exact())},
                        {"original", qs(format(q))},
                        {"decimal", qs(format(q, id, true))},
                        {"choices", buttons},
                        {"choice", qs(id)},
                        {"category", unit(id)               ? qs(unit(id)->category)
                                     : q.dim == Dimension{} ? "Number"
                                                            : "Quantity"}};
                if (q.dim == Dimension{1}) {
                    info["category"] = "Length";
                    auto t = tape(q, precision, rounding);
                    auto base = t.mark.rounded(Rounding::Down);
                    auto anchor = numerator(*base.exact());
                    QStringList labels;
                    for (int j = -10; j <= 10; ++j)
                        labels.append(qs(Integer(anchor + j).str()));
                    info["labels"] = labels;
                    info["offset"] = (t.mark - base).decimal().convert_to<double>();
                    info["delta"] = t.difference.decimal().convert_to<double>();
                    info["between"] = t.difference.compare(0) != 0;
                    info["mark"] = qs(fractional(*t.mark.exact()));
                    info["inches"] = qs(format(q, "in"));
                    info["decimalIn"] = qs(format(q, "decimal-in"));
                    info["difference"] = (t.difference.compare(0) > 0 ? "+" : "") +
                                         qs(t.difference.exact() ? fractional(*t.difference.exact())
                                                                 : t.difference.str() + "\"");
                }
            } catch (const std::exception& e) {
                info = {{"error", e.what()}};
            }
    }
    emit detailChanged();
}
} // namespace thickmarks
