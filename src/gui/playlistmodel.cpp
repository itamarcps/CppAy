#include "playlistmodel.h"
#include "legacy.h"
#include "pt3.h"
#include <QFile>
#include <QFileInfo>
#include <algorithm>

QVariant PlaylistModel::data(const QModelIndex &index, int role) const {
  auto *e = entry(index.row());
  if (!index.isValid() || !e)
    return {};
  switch (role) {
  case Qt::DisplayRole:
  case Title:
    return e->title;
  case Path:
    return e->path;
  case Author:
    return e->author;
  case Format:
    return e->format;
  case Duration:
    return e->seconds;
  case Error:
    return e->metadataError;
  case Marked:
    return e->marked;
  case Row:
    return index.row();
  default:
    return {};
  }
}
QHash<int, QByteArray> PlaylistModel::roleNames() const {
  return {{Path, "filePath"},          {Title, "trackTitle"},
          {Author, "trackAuthor"},     {Format, "trackFormat"},
          {Duration, "trackDuration"}, {Error, "metadataError"},
          {Marked, "trackMarked"},     {Row, "playlistRow"}};
}
void PlaylistModel::append(const QList<PlaylistEntry> &entries) {
  if (entries.isEmpty())
    return;
  beginInsertRows({}, m_entries.size(), m_entries.size() + entries.size() - 1);
  m_entries.append(entries);
  endInsertRows();
  emit countChanged();
  emit totalsChanged();
}
void PlaylistModel::remove(int row) {
  beginRemoveRows({}, row, row);
  m_entries.removeAt(row);
  endRemoveRows();
  emit countChanged();
  emit totalsChanged();
}
void PlaylistModel::move(int from, int to) {
  if (from == to)
    return;
  beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
  m_entries.move(from, to);
  endMoveRows();
  // Rows below the lower edge renumber; the delegates show those numbers.
  auto [first, last] = std::minmax(from, to);
  emit dataChanged(index(first), index(last), {Row});
}
void PlaylistModel::clear() {
  if (m_entries.isEmpty())
    return;
  beginResetModel();
  m_entries.clear();
  endResetModel();
  emit countChanged();
  emit totalsChanged();
}
void PlaylistModel::setRendered(int row, const ay::Song &song, double seconds) {
  if (row < 0 || row >= m_entries.size())
    return;
  auto &e = m_entries[row];
  auto text = QString::fromLocal8Bit(song.title.c_str()).trimmed();
  if (!text.isEmpty())
    e.title = text;
  e.author = QString::fromLocal8Bit(song.author.c_str()).trimmed();
  e.format = QString::fromStdString(song.format);
  e.seconds = seconds;
  e.metadataError.clear();
  emit dataChanged(index(row), index(row));
  emit totalsChanged();
}
void PlaylistModel::mark(int row, bool on) {
  if (row < 0 || row >= m_entries.size() || m_entries[row].marked == on)
    return;
  m_entries[row].marked = on;
  emit dataChanged(index(row), index(row), {Marked});
  emit totalsChanged();
}
void PlaylistModel::mark(const std::function<bool(int)> &chosen) {
  bool any = false;
  for (int i = 0; i < m_entries.size(); ++i)
    if (bool on = chosen(i); m_entries[i].marked != on) {
      m_entries[i].marked = on;
      any = true;
      emit dataChanged(index(i), index(i), {Marked});
    }
  if (any)
    emit totalsChanged();
}
QList<int> PlaylistModel::markedRows() const {
  QList<int> rows;
  for (int i = 0; i < m_entries.size(); ++i)
    if (m_entries[i].marked)
      rows.append(i);
  return rows;
}
void PlaylistModel::reorder(const QList<int> &order) {
  if (order.size() != m_entries.size())
    return;
  QList<PlaylistEntry> entries;
  entries.reserve(order.size());
  for (int row : order)
    entries.append(m_entries[row]);
  beginResetModel();
  m_entries = std::move(entries);
  endResetModel();
}
double PlaylistModel::totalSeconds() const {
  double total = 0;
  for (const auto &e : m_entries)
    if (e.seconds > 0)
      total += e.seconds;
  return total;
}
int PlaylistModel::untimed() const {
  return std::count_if(m_entries.begin(), m_entries.end(),
                       [](const auto &e) { return e.seconds < 0; });
}
int PlaylistModel::markedCount() const {
  return std::count_if(m_entries.begin(), m_entries.end(),
                       [](const auto &e) { return e.marked; });
}
PlaylistFilter::PlaylistFilter(QObject *parent)
    : QSortFilterProxyModel(parent) {
  connect(this, &QAbstractItemModel::rowsInserted, this,
          &PlaylistFilter::countChanged);
  connect(this, &QAbstractItemModel::rowsRemoved, this,
          &PlaylistFilter::countChanged);
  connect(this, &QAbstractItemModel::modelReset, this,
          &PlaylistFilter::countChanged);
  connect(this, &QAbstractItemModel::layoutChanged, this,
          &PlaylistFilter::countChanged);
}
void PlaylistFilter::setText(const QString &text) {
  if (text == m_text)
    return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
  beginFilterChange();
  m_text = text;
  endFilterChange(Direction::Rows);
#else
  m_text = text;
  invalidateRowsFilter();
#endif
  emit countChanged();
}
int PlaylistFilter::sourceRow(int row) const {
  return mapToSource(index(row, 0)).row();
}
int PlaylistFilter::viewRow(int row) const {
  return sourceModel() ? mapFromSource(sourceModel()->index(row, 0)).row()
                       : -1;
}
bool PlaylistFilter::filterAcceptsRow(int row, const QModelIndex &) const {
  auto words = m_text.split(' ', Qt::SkipEmptyParts);
  if (words.isEmpty())
    return true;
  auto *model = static_cast<PlaylistModel *>(sourceModel());
  auto *e = model->entry(row);
  if (!e)
    return false;
  // Every word must appear somewhere: "flexo pt3" narrows by author and type.
  auto text = e->title + ' ' + e->author + ' ' + e->format + ' ' +
              QFileInfo(e->path).fileName();
  for (const auto &word : words)
    if (!text.contains(word, Qt::CaseInsensitive))
      return false;
  return true;
}
PlaylistEntry PlaylistModel::readMetadata(const QString &path,
                                          const ay::Profile &profile) {
  PlaylistEntry e;
  e.path = path;
  e.title = QFileInfo(path).completeBaseName();
  e.format = QFileInfo(path).suffix().toUpper();
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    e.metadataError = file.errorString();
    return e;
  }
  auto header = file.read(202);
  if (header.size() >= 202 &&
      (header.startsWith("ProTracker") || header.startsWith("Vortex"))) {
    auto text = [](QByteArray b) {
      int end = b.indexOf('\0');
      if (end >= 0)
        b.truncate(end);
      return QString::fromLocal8Bit(b).trimmed();
    };
    auto name = text(header.mid(30, 32));
    if (!name.isEmpty())
      e.title = name;
    e.author = text(header.mid(66, 32));
    const bool turbo =
        header[13] >= '7' && header[13] <= '9' && header[98] != 32;
    e.format = turbo ? "PT3 TS" : "PT3";
    // Structural duration scan only: never synthesize PCM during import.
    if (file.size() > 65536) {
      e.metadataError = "PT3 exceeds 64 KiB";
      return e;
    }
    file.seek(0);
    auto bytes = file.readAll();
    try {
      ay::Pt3 player(std::vector<uint8_t>(bytes.begin(), bytes.end()));
      auto interrupts = ay::pt3Duration(player, turbo);
      e.seconds = interrupts / profile.interruptHz;
    } catch (const std::exception &error) {
      e.metadataError = QString::fromUtf8(error.what());
    }
  } else if (std::ranges::count(ay::trackerExtensions(),
                                "." + e.format.toLower().toStdString())) {
    if (file.size() > 65536) {
      e.metadataError = "Tracker module exceeds 64 KiB";
      return e;
    }
    file.seek(0);
    auto bytes = file.readAll();
    try {
      auto player =
          ay::openTracker(std::vector<uint8_t>(bytes.begin(), bytes.end()),
                          "." + e.format.toLower().toStdString());
      auto text = [](const std::string &s) {
        return QString::fromLocal8Bit(s.c_str()).trimmed();
      };
      if (!player->song.title.empty())
        e.title = text(player->song.title);
      if (!player->song.author.empty())
        e.author = text(player->song.author);
      if (!player->song.format.empty())
        e.format = text(player->song.format);
      e.seconds = player->duration(
                      uint64_t(profile.interruptHz * profile.maxSeconds) + 1) /
                  profile.interruptHz;
    } catch (const std::exception &error) {
      e.metadataError = QString::fromUtf8(error.what());
    }
  } else if (header.startsWith("YM3!") || header.startsWith("YM3b")) {
    bool loop = header.startsWith("YM3b");
    auto bytes = file.size() - (loop ? 8 : 4);
    e.format = loop ? "YM3b" : "YM3";
    if (bytes > 0 && bytes % 14 == 0)
      e.seconds = (bytes / 14) / profile.interruptHz;
  } else if (header.startsWith(QByteArray("PSG\x1a", 4))) {
    e.format = "PSG";
  }
  return e;
}
