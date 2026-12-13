#pragma once

#include <QAbstractListModel>
#include <QList>

// Gemeinsame Grundlage aller Listen der Oberfläche: Jede Zeile hat Titel, Untertitel
// und einen kurzen Zusatz am rechten Rand.
class ListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    enum Role { ItemIdRole = Qt::UserRole + 1, TitleRole, SubtitleRole, DetailRole };

    struct Row
    {
        QString id;
        QString title;
        QString subtitle;
        QString detail;
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(m_rows.size()); }
    QString errorMessage() const { return m_errorMessage; }
    Q_INVOKABLE void clearError() { setError({}); }

signals:
    void countChanged();
    void errorMessageChanged();

protected:
    void setRows(const QList<Row> &rows);
    void setError(const QString &message);

private:
    QList<Row> m_rows;
    QString m_errorMessage;
};
