#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>

// The drag-and-drop shelf: a small persistent tray of files, links and text
// snippets dropped onto the island, ready to be dragged out again.
// Files are kept by reference (nothing is copied).
class Shelf : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(int count READ count NOTIFY itemsChanged)

public:
    explicit Shelf(QObject *parent = nullptr);

    QVariantList items() const { return m_items; }
    int count() const { return int(m_items.size()); }

    // Returns how many new items were added.
    Q_INVOKABLE int addUrls(const QList<QUrl> &urls);
    Q_INVOKABLE void addText(const QString &text);
    Q_INVOKABLE void remove(int index);
    Q_INVOKABLE void clear();
    // Files/links open in their default app, text snippets are copied.
    Q_INVOKABLE void activate(int index);
    Q_INVOKABLE void reveal(int index);
    // Every local file on the shelf as file:// URLs.
    Q_INVOKABLE QStringList fileUrls() const;
    // Drops entries whose files were moved or deleted meanwhile.
    Q_INVOKABLE void prune();

Q_SIGNALS:
    void itemsChanged();

private:
    QVariantMap describeUrl(const QUrl &url) const;
    QVariantMap describeText(const QString &text) const;
    bool contains(const QString &key) const;
    void load();
    void save() const;

    QVariantList m_items;
};

// Small helpers shared by the shelf and the transfer list.
namespace Desktop {
QString iconUrl(const QString &iconName);
QString iconForFile(const QString &path);
QString thumbnailFor(const QString &path); // cached freedesktop thumbnail or the image itself
QString sizeText(qint64 bytes);
void reveal(const QString &path);
void open(const QString &pathOrUrl);
void copyText(const QString &text);
}
