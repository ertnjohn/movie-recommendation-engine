#include "graph.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <unordered_set>

namespace {

const std::size_t kMinCommonMovies = 3;
const double kSignificance = 20.0;
const std::size_t kNeighbors = 30;
const std::size_t kMinSupport = 2;

struct Candidate {
    int id;
    double score;
    double tie;
};

std::vector<int> topN(std::vector<Candidate> candidates, std::size_t n) {
    auto better = [](const Candidate& a, const Candidate& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.tie != b.tie) return a.tie > b.tie;
        return a.id < b.id;
    };
    std::size_t count = std::min(n, candidates.size());
    std::partial_sort(candidates.begin(), candidates.begin() + count, candidates.end(), better);

    std::vector<int> ids;
    for (std::size_t i = 0; i < count; ++i) ids.push_back(candidates[i].id);
    return ids;
}

double popularity(const BipartiteGraph& graph, int movieID) {
    return static_cast<double>(graph.usersOf(movieID).size());
}

std::vector<int> notWatchedMovies(const BipartiteGraph& graph, int userID) {
    const RatingMap& watched = graph.moviesOf(userID);
    std::vector<int> result;
    for (const auto& item : graph.movies()) {
        if (!watched.count(item.first)) result.push_back(item.first);
    }
    return result;
}

}

double userMean(const RatingMap& ratings) {
    if (ratings.empty()) return 0.0;
    double sum = 0.0;
    for (const auto& item : ratings) sum += item.second;
    return sum / static_cast<double>(ratings.size());
}

double userSimilarity(const BipartiteGraph& graph, int user1, int user2) {
    const RatingMap* small = &graph.moviesOf(user1);
    const RatingMap* large = &graph.moviesOf(user2);
    if (small->size() > large->size()) std::swap(small, large);

    double meanSmall = userMean(*small);
    double meanLarge = userMean(*large);

    double numerator = 0.0, denomSmall = 0.0, denomLarge = 0.0;
    std::size_t common = 0;
    for (const auto& item : *small) {
        auto other = large->find(item.first);
        if (other == large->end()) continue;
        double a = item.second - meanSmall;
        double b = other->second - meanLarge;
        numerator += a * b;
        denomSmall += a * a;
        denomLarge += b * b;
        common++;
    }

    if (common < kMinCommonMovies || denomSmall == 0.0 || denomLarge == 0.0) return 0.0;

    double pearson = numerator / std::sqrt(denomSmall * denomLarge);
    double shrink = std::min(static_cast<double>(common), kSignificance) / kSignificance;
    return pearson * shrink;
}

std::vector<std::pair<int, double>> findSimilarUsers(const BipartiteGraph& graph, int userID, std::size_t k) {
    std::unordered_set<int> candidates;
    for (const auto& item : graph.moviesOf(userID)) {
        for (const auto& rater : graph.usersOf(item.first)) {
            if (rater.first != userID) candidates.insert(rater.first);
        }
    }

    std::vector<std::pair<int, double>> similar;
    for (int other : candidates) {
        double sim = userSimilarity(graph, userID, other);
        if (sim > 0.0) similar.emplace_back(other, sim);
    }

    std::sort(similar.begin(), similar.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    if (similar.size() > k) similar.resize(k);
    return similar;
}

int findMostSimilarUser(const BipartiteGraph& graph, int userID) {
    auto similar = findSimilarUsers(graph, userID, 1);
    return similar.empty() ? -1 : similar[0].first;
}

std::vector<int> recommendRandom(const BipartiteGraph& graph, int userID, std::size_t n) {
    std::vector<int> notWatched = notWatchedMovies(graph, userID);
    std::mt19937 generator(std::random_device{}());
    std::shuffle(notWatched.begin(), notWatched.end(), generator);
    if (notWatched.size() > n) notWatched.resize(n);
    return notWatched;
}

std::vector<int> recommendByDegree(const BipartiteGraph& graph, int userID, std::size_t n) {
    std::vector<Candidate> candidates;
    for (int movie : notWatchedMovies(graph, userID)) {
        candidates.push_back({movie, popularity(graph, movie), 0.0});
    }
    return topN(candidates, n);
}

std::vector<int> recommendMostSimilar(const BipartiteGraph& graph, int userID, std::size_t n) {
    const RatingMap& watched = graph.moviesOf(userID);
    std::vector<int> result;
    std::unordered_set<int> chosen;

    for (const auto& neighbor : findSimilarUsers(graph, userID, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = userMean(theirMovies);

        std::vector<Candidate> candidates;
        for (const auto& item : theirMovies) {
            if (watched.count(item.first) || chosen.count(item.first)) continue;
            if (item.second < theirMean) continue;
            candidates.push_back({item.first, item.second, popularity(graph, item.first)});
        }
        for (int movie : topN(candidates, n - result.size())) {
            result.push_back(movie);
            chosen.insert(movie);
        }
        if (result.size() >= n) break;
    }
    return result;
}

std::vector<int> MyRecommend(const BipartiteGraph& graph, int userID, std::size_t n) {
    const RatingMap& watched = graph.moviesOf(userID);
    double myMean = userMean(watched);

    struct Accumulator {
        double weighted = 0.0;
        double weights = 0.0;
        std::size_t support = 0;
    };
    std::unordered_map<int, Accumulator> scores;

    for (const auto& neighbor : findSimilarUsers(graph, userID, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = userMean(theirMovies);
        for (const auto& item : theirMovies) {
            if (watched.count(item.first)) continue;
            Accumulator& acc = scores[item.first];
            acc.weighted += neighbor.second * (item.second - theirMean);
            acc.weights += neighbor.second;
            acc.support++;
        }
    }

    std::vector<Candidate> candidates;
    for (const auto& item : scores) {
        const Accumulator& acc = item.second;
        if (acc.support < kMinSupport) continue;
        double predicted = myMean + acc.weighted / acc.weights;
        candidates.push_back({item.first, predicted, static_cast<double>(acc.support)});
    }
    return topN(candidates, n);
}

std::vector<int> recommendKnnRank(const BipartiteGraph& graph, int userID, std::size_t n) {
    const RatingMap& watched = graph.moviesOf(userID);
    std::unordered_map<int, double> scores;
    for (const auto& neighbor : findSimilarUsers(graph, userID, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = userMean(theirMovies);
        for (const auto& item : theirMovies) {
            if (!watched.count(item.first) && item.second > theirMean) scores[item.first] += neighbor.second;
        }
    }
    std::vector<Candidate> candidates;
    for (const auto& item : scores) candidates.push_back({item.first, item.second, popularity(graph, item.first)});
    return topN(candidates, n);
}

std::vector<int> recommendRP3beta(const BipartiteGraph& graph, int userID, std::size_t n) {
    const double beta = 0.5;
    auto sumOf = [](const RatingMap& ratings) {
        double sum = 0.0;
        for (const auto& item : ratings) sum += item.second;
        return sum;
    };

    const RatingMap& watched = graph.moviesOf(userID);
    double mySum = sumOf(watched);
    std::unordered_map<int, double> userWeight;
    for (const auto& item : watched) {
        const RatingMap& raters = graph.usersOf(item.first);
        double movieSum = sumOf(raters);
        for (const auto& rater : raters) {
            if (rater.first != userID) userWeight[rater.first] += (item.second / mySum) * (rater.second / movieSum);
        }
    }

    std::unordered_map<int, double> scores;
    for (const auto& user : userWeight) {
        const RatingMap& theirMovies = graph.moviesOf(user.first);
        double theirSum = sumOf(theirMovies);
        for (const auto& item : theirMovies) {
            if (!watched.count(item.first)) scores[item.first] += user.second * item.second / theirSum;
        }
    }

    std::vector<Candidate> candidates;
    for (const auto& item : scores) {
        double degree = popularity(graph, item.first);
        candidates.push_back({item.first, item.second / std::pow(degree, beta), degree});
    }
    return topN(candidates, n);
}
