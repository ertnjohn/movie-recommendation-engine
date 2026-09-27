#include "dataset.h"

#include <algorithm>

namespace {

long long daysFromCivil(long long y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

bool readNumber(const std::string& text, std::size_t from, std::size_t length, int& out) {
    out = 0;
    for (std::size_t i = from; i < from + length; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        out = out * 10 + (text[i] - '0');
    }
    return true;
}

}

bool parseDate(const std::string& text, long long& seconds) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    int year = 0, month = 0, day = 0;
    if (!readNumber(text, 0, 4, year) || !readNumber(text, 5, 2, month) || !readNumber(text, 8, 2, day)) return false;
    if (month < 1 || month > 12 || day < 1 || day > 31) return false;
    seconds = daysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day)) * 86400;
    return true;
}

TimeSplit makeTimeSplit(std::vector<RatingRow> rows, long long infoEnd, long long labelEnd, double likeThreshold,
                        long long recentSeconds) {
    TimeSplit split;
    split.infoEnd = infoEnd;
    split.labelEnd = labelEnd;

    std::vector<RatingRow> window;
    std::size_t kept = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const RatingRow& row = rows[i];
        if (row.time < infoEnd) {
            rows[kept++] = row;
        } else if (row.time < labelEnd && row.rating >= likeThreshold) {
            window.push_back(row);
        }
    }
    rows.resize(kept);
    rows.shrink_to_fit();
    split.history = std::move(rows);

    std::sort(split.history.begin(), split.history.end(), [](const RatingRow& a, const RatingRow& b) {
        if (a.user != b.user) return a.user < b.user;
        if (a.time != b.time) return a.time < b.time;
        return a.movie < b.movie;
    });

    for (std::size_t i = 0; i < split.history.size();) {
        std::size_t j = i;
        while (j < split.history.size() && split.history[j].user == split.history[i].user) ++j;
        split.historyRange[split.history[i].user] = {i, j};
        i = j;
    }

    for (const RatingRow& row : split.history) split.graph.addEdge(row.user, row.movie, row.rating);

    for (const auto& item : split.graph.movies()) {
        MovieStats stats;
        stats.count = static_cast<int>(item.second.size());
        stats.mean = userMean(item.second);
        split.movieStats[item.first] = stats;
    }
    for (const RatingRow& row : split.history) {
        if (row.time >= infoEnd - recentSeconds) split.movieStats[row.movie].recent++;
    }

    for (const RatingRow& row : window) {
        if (!split.graph.hasMovie(row.movie)) continue;
        if (split.graph.hasUser(row.user) && split.graph.moviesOf(row.user).count(row.movie)) continue;
        split.targets[row.user].insert(row.movie);
    }
    return split;
}

std::size_t historySize(const TimeSplit& split, int user) {
    auto found = split.historyRange.find(user);
    return found == split.historyRange.end() ? 0 : found->second.second - found->second.first;
}

Query lastRatings(const TimeSplit& split, int user, std::size_t count) {
    Query query;
    query.selfId = user;
    auto found = split.historyRange.find(user);
    if (found == split.historyRange.end()) return query;
    std::size_t begin = found->second.first;
    std::size_t end = found->second.second;
    std::size_t start = end - std::min(count, end - begin);
    for (std::size_t i = start; i < end; ++i) query.profile[split.history[i].movie] = split.history[i].rating;
    return query;
}
