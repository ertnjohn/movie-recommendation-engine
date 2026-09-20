#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "graph.h"

namespace {

const std::size_t kMaxReportedErrors = 5;

void reportBadLine(const std::string& fileName, std::size_t lineNo, const std::string& why, std::size_t& skipped) {
    if (skipped < kMaxReportedErrors) {
        std::cerr << "Warning: " << fileName << ":" << lineNo << ": " << why << ", line skipped\n";
    }
    skipped++;
}

bool parseInt(const std::string& text, int& out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    long value = std::strtol(text.c_str(), &end, 10);
    if (*end != '\0' || errno == ERANGE || value < std::numeric_limits<int>::min() ||
        value > std::numeric_limits<int>::max()) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

bool parseDouble(const std::string& text, double& out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    out = std::strtod(text.c_str(), &end);
    return *end == '\0' && errno != ERANGE;
}

bool parseLong(const std::string& text, long long& out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    out = std::strtoll(text.c_str(), &end, 10);
    return *end == '\0' && errno != ERANGE;
}

int columnIndex(const std::vector<std::string>& header, const std::string& name) {
    for (std::size_t i = 0; i < header.size(); ++i) {
        if (header[i] == name) return static_cast<int>(i);
    }
    return -1;
}

std::string trimRight(const std::string& s) {
    std::size_t end = s.find_last_not_of(" \t");
    return end == std::string::npos ? "" : s.substr(0, end + 1);
}

int yearFromTitle(const std::string& title) {
    if (title.size() < 6 || title.back() != ')') return 0;
    std::size_t open = title.size() - 6;
    if (title[open] != '(') return 0;
    int year = 0;
    for (std::size_t i = open + 1; i < title.size() - 1; ++i) {
        if (title[i] < '0' || title[i] > '9') return 0;
        year = year * 10 + (title[i] - '0');
    }
    return year;
}

std::vector<std::string> splitGenres(const std::string& text) {
    std::vector<std::string> genres;
    if (text.empty() || text == "(no genres listed)") return genres;
    std::size_t start = 0;
    while (true) {
        std::size_t bar = text.find('|', start);
        genres.push_back(text.substr(start, bar - start));
        if (bar == std::string::npos) break;
        start = bar + 1;
    }
    return genres;
}

bool openCsv(const std::string& fileName, std::ifstream& in, std::vector<std::string>& header, LoadResult& result) {
    in.open(fileName);
    if (!in) {
        result.error = "cannot open '" + fileName + "'";
        return false;
    }
    std::string line;
    if (!std::getline(in, line) || !splitCsvLine(line, header)) {
        result.error = "'" + fileName + "' is empty or has a broken header";
        return false;
    }
    return true;
}

}

bool splitCsvLine(const std::string& line, std::vector<std::string>& fields) {
    fields.clear();
    std::string field;
    bool inQuotes = false;

    std::size_t length = line.size();
    if (length > 0 && line[length - 1] == '\r') length--;

    for (std::size_t i = 0; i < length; ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c != '"') {
                field += c;
            } else if (i + 1 < length && line[i + 1] == '"') {
                field += '"';
                ++i;
            } else {
                inQuotes = false;
            }
        } else if (c == '"') {
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(field);
            field.clear();
        } else {
            field += c;
        }
    }
    fields.push_back(field);
    return !inQuotes;
}

LoadResult loadMovies(const std::string& fileName, MovieCatalog& catalog) {
    LoadResult result;
    std::ifstream in;
    std::vector<std::string> fields;
    if (!openCsv(fileName, in, fields, result)) return result;

    int idCol = columnIndex(fields, "movieId");
    int titleCol = columnIndex(fields, "title");
    int genresCol = columnIndex(fields, "genres");
    if (idCol < 0 || titleCol < 0 || genresCol < 0) {
        result.error = "'" + fileName + "' must have movieId, title and genres columns";
        return result;
    }
    std::size_t columns = fields.size();

    std::string line;
    std::size_t lineNo = 1;
    while (std::getline(in, line)) {
        lineNo++;
        if (line.empty() || line == "\r") continue;
        if (!splitCsvLine(line, fields) || fields.size() != columns) {
            reportBadLine(fileName, lineNo, "wrong number of fields", result.skipped);
            continue;
        }
        Movie movie;
        if (!parseInt(fields[idCol], movie.id)) {
            reportBadLine(fileName, lineNo, "invalid movieId", result.skipped);
            continue;
        }
        if (catalog.count(movie.id)) {
            reportBadLine(fileName, lineNo, "duplicate movieId " + fields[idCol], result.skipped);
            continue;
        }
        movie.title = trimRight(fields[titleCol]);
        movie.year = yearFromTitle(movie.title);
        movie.genres = splitGenres(fields[genresCol]);
        catalog.emplace(movie.id, std::move(movie));
        result.loaded++;
    }
    result.ok = true;
    return result;
}

namespace {

LoadResult readRatings(const std::string& fileName,
                       const std::function<void(int, int, double, long long)>& onRow) {
    LoadResult result;
    std::ifstream in;
    std::vector<std::string> fields;
    if (!openCsv(fileName, in, fields, result)) return result;

    int userCol = columnIndex(fields, "userId");
    int movieCol = columnIndex(fields, "movieId");
    int ratingCol = columnIndex(fields, "rating");
    int timeCol = columnIndex(fields, "timestamp");
    if (userCol < 0 || movieCol < 0 || ratingCol < 0) {
        result.error = "'" + fileName + "' must have userId, movieId and rating columns";
        return result;
    }
    std::size_t columns = fields.size();

    std::string line;
    std::size_t lineNo = 1;
    while (std::getline(in, line)) {
        lineNo++;
        if (line.empty() || line == "\r") continue;
        if (!splitCsvLine(line, fields) || fields.size() != columns) {
            reportBadLine(fileName, lineNo, "wrong number of fields", result.skipped);
            continue;
        }
        int userId = 0, movieId = 0;
        double rating = 0;
        long long time = 0;
        if (!parseInt(fields[userCol], userId) || !parseInt(fields[movieCol], movieId) ||
            !parseDouble(fields[ratingCol], rating) || (timeCol >= 0 && !parseLong(fields[timeCol], time))) {
            reportBadLine(fileName, lineNo, "invalid number", result.skipped);
            continue;
        }
        if (rating <= 0.0 || rating > 5.0) {
            reportBadLine(fileName, lineNo, "rating out of range (0, 5]", result.skipped);
            continue;
        }
        onRow(userId, movieId, rating, time);
        result.loaded++;
    }
    result.ok = true;
    return result;
}

}

LoadResult loadRatings(const std::string& fileName, BipartiteGraph& graph) {
    return readRatings(fileName, [&](int user, int movie, double rating, long long) {
        graph.addEdge(user, movie, rating);
    });
}

LoadResult loadRatingRows(const std::string& fileName, std::vector<RatingRow>& rows,
                          const std::function<bool(int)>& keepUser) {
    return readRatings(fileName, [&](int user, int movie, double rating, long long time) {
        if (keepUser && !keepUser(user)) return;
        rows.push_back({user, movie, static_cast<float>(rating), time});
    });
}
