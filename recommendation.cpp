#include "graph.h"

#include <algorithm>
#include <cmath>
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

Ranking topN(std::vector<Candidate> candidates, std::size_t n) {
    auto better = [](const Candidate& a, const Candidate& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.tie != b.tie) return a.tie > b.tie;
        return a.id < b.id;
    };
    std::size_t count = std::min(n, candidates.size());
    std::partial_sort(candidates.begin(), candidates.begin() + count, candidates.end(), better);

    Ranking ranking;
    ranking.reserve(count);
    for (std::size_t i = 0; i < count; ++i) ranking.push_back({candidates[i].id, candidates[i].score});
    return ranking;
}

double popularity(const BipartiteGraph& graph, int movieID) {
    return static_cast<double>(graph.usersOf(movieID).size());
}

class SeenMovies {
public:
    SeenMovies(const BipartiteGraph& graph, const Query& query)
        : profile(query.profile),
          own(query.selfId >= 0 && graph.hasUser(query.selfId) ? &graph.moviesOf(query.selfId) : nullptr) {}

    bool operator()(int movie) const { return profile.count(movie) > 0 || (own && own->count(movie) > 0); }

private:
    const RatingMap& profile;
    const RatingMap* own;
};

double sumOf(const RatingMap& ratings) {
    double sum = 0.0;
    for (const auto& item : ratings) sum += item.second;
    return sum;
}

}

Query queryForUser(const BipartiteGraph& graph, int userId) {
    Query query;
    query.profile = graph.moviesOf(userId);
    query.selfId = userId;
    return query;
}

std::vector<int> movieIds(const Ranking& ranking) {
    std::vector<int> ids;
    ids.reserve(ranking.size());
    for (const ScoredMovie& item : ranking) ids.push_back(item.movie);
    return ids;
}

double userMean(const RatingMap& ratings) {
    if (ratings.empty()) return 0.0;
    return sumOf(ratings) / static_cast<double>(ratings.size());
}

double userSimilarity(const RatingMap& first, const RatingMap& second) {
    const RatingMap* small = &first;
    const RatingMap* large = &second;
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

std::vector<std::pair<int, double>> findSimilarUsers(const BipartiteGraph& graph, const Query& query, std::size_t k) {
    struct Overlap {
        double dot = 0.0;
        double mine = 0.0;
        double theirs = 0.0;
        std::size_t common = 0;
    };
    std::vector<Overlap> overlap(static_cast<std::size_t>(graph.maxUserId()) + 1);
    std::vector<int> touched;
    double myMean = userMean(query.profile);

    for (const auto& item : query.profile) {
        if (!graph.hasMovie(item.first)) continue;
        double a = item.second - myMean;
        for (const auto& rater : graph.usersOf(item.first)) {
            if (rater.first == query.selfId) continue;
            Overlap& o = overlap[static_cast<std::size_t>(rater.first)];
            if (o.common == 0) touched.push_back(rater.first);
            double b = rater.second - graph.userAverage(rater.first);
            o.dot += a * b;
            o.mine += a * a;
            o.theirs += b * b;
            o.common++;
        }
    }

    std::vector<std::pair<int, double>> similar;
    for (int other : touched) {
        const Overlap& o = overlap[static_cast<std::size_t>(other)];
        if (o.common < kMinCommonMovies || o.mine == 0.0 || o.theirs == 0.0) continue;
        double pearson = o.dot / std::sqrt(o.mine * o.theirs);
        double shrink = std::min(static_cast<double>(o.common), kSignificance) / kSignificance;
        double sim = pearson * shrink;
        if (sim > 0.0) similar.emplace_back(other, sim);
    }

    std::sort(similar.begin(), similar.end(), [](const auto& a, const auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    if (similar.size() > k) similar.resize(k);
    return similar;
}

int findMostSimilarUser(const BipartiteGraph& graph, const Query& query) {
    auto similar = findSimilarUsers(graph, query, 1);
    return similar.empty() ? -1 : similar[0].first;
}

Ranking recommendRandom(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    SeenMovies seen(graph, query);
    std::vector<int> notWatched;
    for (const auto& item : graph.movies()) {
        if (!seen(item.first)) notWatched.push_back(item.first);
    }
    std::mt19937 generator(std::random_device{}());
    std::shuffle(notWatched.begin(), notWatched.end(), generator);
    if (notWatched.size() > n) notWatched.resize(n);

    Ranking ranking;
    for (std::size_t i = 0; i < notWatched.size(); ++i) {
        ranking.push_back({notWatched[i], static_cast<double>(notWatched.size() - i)});
    }
    return ranking;
}

Ranking recommendByDegree(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    SeenMovies seen(graph, query);
    std::vector<Candidate> candidates;
    for (const auto& item : graph.movies()) {
        if (!seen(item.first)) candidates.push_back({item.first, static_cast<double>(item.second.size()), 0.0});
    }
    return topN(candidates, n);
}

Ranking recommendMostSimilar(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    SeenMovies seen(graph, query);
    Ranking ranking;
    std::unordered_set<int> chosen;

    for (const auto& neighbor : findSimilarUsers(graph, query, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = graph.userAverage(neighbor.first);

        std::vector<Candidate> candidates;
        for (const auto& item : theirMovies) {
            if (seen(item.first) || chosen.count(item.first)) continue;
            if (item.second < theirMean) continue;
            candidates.push_back({item.first, item.second, popularity(graph, item.first)});
        }
        for (const ScoredMovie& pick : topN(candidates, n - ranking.size())) {
            ranking.push_back({pick.movie, static_cast<double>(n - ranking.size())});
            chosen.insert(pick.movie);
        }
        if (ranking.size() >= n) break;
    }
    return ranking;
}

Ranking MyRecommend(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    SeenMovies seen(graph, query);
    double myMean = userMean(query.profile);

    struct Accumulator {
        double weighted = 0.0;
        double weights = 0.0;
        std::size_t support = 0;
    };
    std::unordered_map<int, Accumulator> scores;

    for (const auto& neighbor : findSimilarUsers(graph, query, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = graph.userAverage(neighbor.first);
        for (const auto& item : theirMovies) {
            if (seen(item.first)) continue;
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

Ranking recommendKnnRank(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    SeenMovies seen(graph, query);
    std::unordered_map<int, double> scores;
    for (const auto& neighbor : findSimilarUsers(graph, query, kNeighbors)) {
        const RatingMap& theirMovies = graph.moviesOf(neighbor.first);
        double theirMean = graph.userAverage(neighbor.first);
        for (const auto& item : theirMovies) {
            if (!seen(item.first) && item.second > theirMean) scores[item.first] += neighbor.second;
        }
    }
    std::vector<Candidate> candidates;
    for (const auto& item : scores) candidates.push_back({item.first, item.second, popularity(graph, item.first)});
    return topN(candidates, n);
}

Ranking recommendRP3beta(const BipartiteGraph& graph, const Query& query, std::size_t n) {
    const double beta = 0.5;
    SeenMovies seen(graph, query);

    double mySum = sumOf(query.profile);
    std::vector<double> userWeight(static_cast<std::size_t>(graph.maxUserId()) + 1, 0.0);
    std::vector<int> walkers;
    for (const auto& item : query.profile) {
        if (!graph.hasMovie(item.first)) continue;
        double movieSum = graph.movieTotal(item.first);
        for (const auto& rater : graph.usersOf(item.first)) {
            if (rater.first == query.selfId) continue;
            double& weight = userWeight[static_cast<std::size_t>(rater.first)];
            if (weight == 0.0) walkers.push_back(rater.first);
            weight += (item.second / mySum) * (rater.second / movieSum);
        }
    }

    std::vector<double> scores(static_cast<std::size_t>(graph.maxMovieId()) + 1, 0.0);
    std::vector<int> reached;
    for (int user : walkers) {
        double step = userWeight[static_cast<std::size_t>(user)] / graph.userTotal(user);
        for (const auto& item : graph.moviesOf(user)) {
            double& score = scores[static_cast<std::size_t>(item.first)];
            if (score == 0.0) reached.push_back(item.first);
            score += step * item.second;
        }
    }

    std::vector<Candidate> candidates;
    for (int movie : reached) {
        if (seen(movie)) continue;
        double degree = popularity(graph, movie);
        candidates.push_back({movie, scores[static_cast<std::size_t>(movie)] / std::pow(degree, beta), degree});
    }
    return topN(candidates, n);
}
