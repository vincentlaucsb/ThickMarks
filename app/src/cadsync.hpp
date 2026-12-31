#pragma once
#include <QJsonArray>
#include <QJsonObject>

namespace thickmarks {
// The archive owns the mappings. This disposable log belongs to the file on disk.
class CadSync {
  public:
    void open(QString project, QString id);
    void saveAs(QString project, QString id);
    void associate(QString model, QString uid, bool incomplete = false);
    void synchronized(QString operation, const QJsonObject& values, const QByteArray& hash);
    void imported(QString key, double from, double to);
    void unlink();
    QString model() const {
        return path;
    }
    QString documentId() const {
        return link["documentId"].toString();
    }
    QJsonObject baseline() const {
        return link["lastSync"].toObject()["values"].toObject();
    }
    QJsonArray history() const {
        return link["history"].toArray();
    }
    QString message() const {
        return warning;
    }
    int revision() const {
        return link["revision"].toInt();
    }

  private:
    QString file, projectId, path, warning;
    QJsonObject root, link;
    QByteArray original;
    bool blocked = false;
    void append(QString op, QJsonObject changes);
    void write();
};
} // namespace thickmarks
