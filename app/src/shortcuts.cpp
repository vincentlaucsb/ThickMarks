#include "shortcuts.hpp"
#include <QDir>
#include <QStandardPaths>

namespace thickmarks {
namespace {
struct Command {
    QString id, title;
    QKeySequence initial;
};

const Command commands[] = {
#ifdef Q_OS_MACOS
    {"insert", "Insert variable", Qt::CTRL | Qt::SHIFT | Qt::Key_I},
#else
    {"insert", "Insert variable", Qt::CTRL | Qt::Key_Space},
#endif
    {"create", "New document", Qt::CTRL | Qt::Key_N},
    {"open", "Open document", Qt::CTRL | Qt::Key_O},
    {"save", "Save", Qt::CTRL | Qt::Key_S},
    {"saveAs", "Save As", Qt::CTRL | Qt::SHIFT | Qt::Key_S},
    {"markdown", "Export Markdown", Qt::CTRL | Qt::SHIFT | Qt::Key_E},
    {"copy", "Copy inspected result", Qt::CTRL | Qt::SHIFT | Qt::Key_C}};

QString problem(const QKeySequence& sequence) {
    if (sequence.isEmpty())
        return {};
    const auto key = sequence[0].key();
    const auto modifiers = sequence[0].keyboardModifiers();
    bool functionKey = key >= Qt::Key_F1 && key <= Qt::Key_F35;
    bool printable = key >= Qt::Key_Space && key < Qt::Key_Escape;
    if (sequence.count() != 1 ||
        (!functionKey &&
         (!printable || !(modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))))
        return "Use a modifier with a character, or a function key.";
    for (auto shortcut :
         {QKeySequence::Cut, QKeySequence::Copy, QKeySequence::Paste, QKeySequence::Undo,
          QKeySequence::Redo, QKeySequence::SelectAll, QKeySequence::Close, QKeySequence::Quit})
        if (QKeySequence::keyBindings(shortcut).contains(sequence))
            return "That shortcut is reserved for editing or closing the window.";
    return {};
}
} // namespace

Shortcuts::Shortcuts(QString directory)
    : prefs(QDir(directory.isEmpty()
                     ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                     : directory)
                .filePath("shortcuts.ini"),
            QSettings::IniFormat) {
    for (const auto& command : commands) {
        auto key = QKeySequence::fromString(
            prefs.value(command.id, command.initial.toString()).toString());
        if (!problem(key).isEmpty() || (!key.isEmpty() && keys.values().contains(key))) {
            reset();
            break;
        }
        keys.insert(command.id, key);
    }
}

QStringList Shortcuts::actions() const {
    QStringList ids;
    for (const auto& command : commands)
        ids.append(command.id);
    return ids;
}

QVariantMap Shortcuts::bindings() const {
    QVariantMap result;
    for (const auto& command : commands) {
        auto key = keys.value(command.id);
        result.insert(command.id, QVariantMap{{"title", command.title},
                                              {"sequence", key.toString()},
                                              {"label", key.toString(QKeySequence::NativeText)}});
    }
    return result;
}

QString Shortcuts::assign(const QString& action, int key, int modifiers) {
    if (!keys.contains(action))
        return "Unknown action.";
    QKeySequence sequence;
    if (key != Qt::Key_Backspace) {
        sequence =
            QKeySequence(QKeyCombination(Qt::KeyboardModifiers::fromInt(modifiers), Qt::Key(key)));
        if (auto error = problem(sequence); !error.isEmpty())
            return error;
        for (const auto& command : commands)
            if (action != command.id && keys.value(command.id) == sequence)
                return "Already assigned to " + command.title + ".";
    }
    keys[action] = sequence;
    prefs.setValue(action, sequence.toString());
    emit changed();
    return {};
}

void Shortcuts::reset() {
    for (const auto& command : commands) {
        keys[command.id] = command.initial;
        prefs.remove(command.id);
    }
    emit changed();
}
} // namespace thickmarks
