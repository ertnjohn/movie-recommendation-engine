#ifndef DATASET_H
#define DATASET_H

#include <cstddef>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "graph.h"

bool parseDate(const std::string& text, long long& seconds);

struct MovieStats {
    int count = 0;
    double mean = 0.0;
    int recent = 0;
};

struct TimeSplit {
    long long infoEnd = 0;
    long long labelEnd = 0;
    BipartiteGraph graph;
    std::vector<RatingRow> history;
    std::unordered_map<int, std::pair<std::size_t, std::size_t>> historyRange;
    std::unordered_map<int, std::unordered_set<int>> targets;
    std::unordered_map<int, MovieStats> movieStats;
};

TimeSplit makeTimeSplit(std::vector<RatingRow> rows, long long infoEnd, long long labelEnd,
                        double likeThreshold = 4.0, long long recentSeconds = 90LL * 86400);

std::size_t historySize(const TimeSplit& split, int user);
Query lastRatings(const TimeSplit& split, int user, std::size_t count);

#endif
