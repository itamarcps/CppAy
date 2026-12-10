#pragma once
#include "engine.h"
#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <atomic>
#include <functional>

struct PlaylistEntry {
  QString path, title, author, format, metadataError;
  double seconds = -1;
  bool marked = false;
};

// Only the GUI thread mutates this model. Import workers return plain entries.
class PlaylistModel : public QAbstractListModel {
  Q_OBJECT
  Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
  Q_PROPERTY(double totalSeconds READ totalSeconds NOTIFY totalsChanged)
  Q_PROPERTY(int untimed READ untimed NOTIFY totalsChanged)
  Q_PROPERTY(int markedCount READ markedCount NOTIFY totalsChanged)
public:
  enum Role {
    Path = Qt::UserRole + 1,
    Title,
    Author,
    Format,
    Duration,
    Error,
    Marked,
    Row
  };
  explicit PlaylistModel(QObject *parent = nullptr)
      : QAbstractListModel(parent) {}
  int rowCount(const QModelIndex &parent = {}) const override {
    return parent.isValid() ? 0 : m_entries.size();
  }
  QVariant data(const QModelIndex &, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  void append(const QList<PlaylistEntry> &);
  void remove(int);
  void move(int, int);
  void clear();
  void setRendered(int, const ay::Song &, double);
  void mark(int, bool);
  void mark(const std::function<bool(int)> &);
  void markOnly(int row) {
    mark([row](int i) { return i == row; });
  }
  QList<int> markedRows() const;
  // Rows of the new order, by their current index.
  void reorder(const QList<int> &);
  double totalSeconds() const;
  int untimed() const;
  int markedCount() const;
  const PlaylistEntry *entry(int row) const {
    return row >= 0 && row < m_entries.size() ? &m_entries[row] : nullptr;
  }
  static PlaylistEntry readMetadata(const QString &, const ay::Profile &);
signals:
  void countChanged();
  void totalsChanged();

private:
  QList<PlaylistEntry> m_entries;
};

// Text filter over the playlist; rows keep their playlist numbering.
class PlaylistFilter : public QSortFilterProxyModel {
  Q_OBJECT
  Q_PROPERTY(int count READ count NOTIFY countChanged)
  QString m_text;

public:
  explicit PlaylistFilter(QObject *parent = nullptr);
  QString text() const { return m_text; }
  void setText(const QString &);
  int count() const { return rowCount(); }
  int sourceRow(int row) const;
  int viewRow(int row) const;
  bool accepts(int row) const { return viewRow(row) >= 0; }

protected:
  bool filterAcceptsRow(int, const QModelIndex &) const override;
signals:
  void countChanged();
};
