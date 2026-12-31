#pragma once
#include <QAbstractTableModel>
#include <QJSValue>
#include <QVariant>
#include <thickmarks/book.hpp>
namespace thickmarks {
class Cad;
class SketchBridge;
class Grid : public QAbstractTableModel {
    Q_OBJECT
    Q_PROPERTY(QString checks READ checks NOTIFY viewChanged)
    Q_PROPERTY(bool sketchEnabled READ sketchEnabled CONSTANT)
    Q_PROPERTY(QObject* sketchBridge READ sketchBridge NOTIFY viewChanged)
    Q_PROPERTY(QVariantMap workshop READ workshop NOTIFY viewChanged)
    Q_PROPERTY(bool sheet READ isSheet NOTIFY tabChanged)
    Q_PROPERTY(bool project READ isProject NOTIFY tabChanged)
    Q_PROPERTY(QVariantList items READ items NOTIFY tabChanged)
    Q_PROPERTY(bool scratchpad READ hasPad NOTIFY tabChanged)
    Q_PROPERTY(bool sketch READ hasSketch NOTIFY tabChanged)
    Q_PROPERTY(QStringList tabs READ tabs NOTIFY tabChanged)
    Q_PROPERTY(int current READ current NOTIFY tabChanged)
    Q_PROPERTY(QVariantMap info READ info NOTIFY selectionChanged)
    Q_PROPERTY(QStringList suggestions READ suggestions NOTIFY tabChanged)
  public:
    Grid();
    Q_INVOKABLE QObject* inspection();
    void projectFile(QString path, bool saving);
    Q_PROPERTY(QString inspectionTitle READ inspectionTitle NOTIFY viewChanged)
    QString inspectionTitle() const;
    QString checks() const;
    bool sketchEnabled() const;
    QObject* sketchBridge();
    std::string sketchId() const;
    Q_INVOKABLE void flushSketch(QJSValue callback);
    Book book;
    int current() const {
        return tab;
    }
    bool isSheet() const {
        return bool(active().sheet);
    }
    bool isProject() const {
        return native;
    }
    Document& active() {
        return book.project.documents.at(primary);
    }
    const Document& active() const {
        return book.project.documents.at(primary);
    }
    void load(Project, bool project);
    void promote();
    QStringList tabs() const;
    QVariantList items() const;
    bool hasPad() const {
        return padIndex >= 0;
    }
    bool hasSketch() const {
        return sketchIndex >= 0;
    }
    Document* padDocument() {
        return hasPad() ? &book.project.documents.at(padIndex) : nullptr;
    }
    Sketch& drawing() {
        return book.project.documents.at(sketchIndex).sketch.value();
    }
    Q_INVOKABLE void addSketch();
    Q_INVOKABLE void arrange(QString id, bool separate);
    Q_INVOKABLE void shareItem(QString id, bool show);
    Q_INVOKABLE void openSolo(QString id);
    Q_INVOKABLE void renameItem(QString id, QString name);
    QStringList suggestions() const;
    QVariantMap info() const;
    int rowCount(const QModelIndex& = {}) const override;
    int columnCount(const QModelIndex& = {}) const override;
    QVariant data(const QModelIndex&, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QVariant headerData(int, Qt::Orientation, int) const override;
    Q_INVOKABLE void activate(int);
    Q_INVOKABLE void add(bool spreadsheet);
    Q_INVOKABLE void rename(QString);
    Q_INVOKABLE void reorder(int);
    Q_INVOKABLE void select(int row, int col, bool extend = false);
    Q_INVOKABLE void go(QString address);
    Q_INVOKABLE void commit(QString);
    Q_INVOKABLE void stepCounter(int row, int column, int delta);
    Q_INVOKABLE void alias(QString);
    Q_INVOKABLE void formatCells(QString unit, int divisions, int mode, bool defaults);
    Q_INVOKABLE void action(QString);
    Q_INVOKABLE void filter(QString);
    Q_INVOKABLE void find(QString, QString replacement = {}, bool replace = false);
    Q_INVOKABLE void history(bool redo);
    std::string evaluatedCsv() const;
    QVariantMap workshop() const;
    Q_INVOKABLE void setView(int);
    Q_INVOKABLE void mapView(QString name, QString type, QVariantMap columns, bool header,
                             bool add);
    Q_INVOKABLE void editItem(QString row, QString role, QString text);
    Q_INVOKABLE void options(QString sortBy, bool hide, QString filter);
    Q_INVOKABLE void itemAction(QString row, QString op);
  signals:
    void viewChanged();
    void tabChanged();
    void selectionChanged();
    void sheetValuesChanged();
    void tabActivated();
    void edited();
    void failed(QString);

  private:
    friend class Cad;
    Cad* cad = nullptr;
    QString projectPath;
    friend class SketchBridge;
#ifdef THICKMARKS_SKETCH
    SketchBridge* bridge = nullptr;
#endif
    struct Change {
        std::vector<Edit> edits;
        std::string snapshot;
        std::map<std::string, std::string> afterPads;
    };
    std::vector<Change> undo, redo;
    void selectTab(int);
    void addItem(QString type);
    int primary = 0, padIndex = 0, sketchIndex = -1;
    int tab = 0, viewIndex = -1;
    QString viewSort, viewFilter;
    mutable std::optional<QVariantMap> cachedView;
    QVariantMap buildView() const;
    bool hideDone = false;
    bool native = false;
    Pos cursor{}, anchor{};
    std::vector<int> order;
    int sort = -1;
    bool descending = false;
    QString query;
    QString clipboard;
    Cell origin;
    bool cutting = false;
    int source(int row) const;
    Cell cell(Pos p) const;
    void refresh();
    void publish();
    void reset();
    void apply(const std::vector<Edit>&);
    void structural(const std::function<void()>&);
    void guarded(const std::function<void()>&);
};
} // namespace thickmarks
