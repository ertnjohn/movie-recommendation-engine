#ifndef GRAPH_H
#define GRAPH_H

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct Movie {
    int id = 0;
    std::string title;
    int year = 0;
    std::vector<std::string> genres;
};

typedef std::unordered_map<int, Movie> MovieCatalog;

struct RatingRow {
    int user = 0;
    int movie = 0;
    float rating = 0.0f;
    long long time = 0;
};
typedef std::unordered_map<int, double> RatingMap;

class BipartiteGraph {
private:
    std::unordered_map<int, RatingMap> userEdges;
    std::unordered_map<int, RatingMap> movieEdges;
    std::unordered_map<int, double> userTotals;
    std::unordered_map<int, double> movieTotals;
    std::size_t edgeCount = 0;
    int maxUser = 0;
    int maxMovie = 0;

public:
    void addEdge(int userId, int movieId, double rating) {
        RatingMap& mine = userEdges[userId];
        auto found = mine.find(movieId);
        if (found != mine.end()) {
            userTotals[userId] -= found->second;
            movieTotals[movieId] -= found->second;
            found->second = rating;
        } else {
            mine.emplace(movieId, rating);
            edgeCount++;
        }
        movieEdges[movieId][userId] = rating;
        userTotals[userId] += rating;
        movieTotals[movieId] += rating;
        if (userId > maxUser) maxUser = userId;
        if (movieId > maxMovie) maxMovie = movieId;
    }

    bool hasUser(int userId) const { return userEdges.count(userId) > 0; }
    bool hasMovie(int movieId) const { return movieEdges.count(movieId) > 0; }

    const RatingMap& moviesOf(int userId) const { return userEdges.at(userId); }
    const RatingMap& usersOf(int movieId) const { return movieEdges.at(movieId); }

    double userTotal(int userId) const { return userTotals.at(userId); }
    double movieTotal(int movieId) const { return movieTotals.at(movieId); }
    double userAverage(int userId) const {
        return userTotals.at(userId) / static_cast<double>(userEdges.at(userId).size());
    }

    int maxUserId() const { return maxUser; }
    int maxMovieId() const { return maxMovie; }

    const std::unordered_map<int, RatingMap>& users() const { return userEdges; }
    const std::unordered_map<int, RatingMap>& movies() const { return movieEdges; }
    std::size_t edges() const { return edgeCount; }
};

struct LoadResult {
    bool ok = false;
    std::size_t loaded = 0;
    std::size_t skipped = 0;
    std::string error;
};

bool splitCsvLine(const std::string& line, std::vector<std::string>& fields);
LoadResult loadMovies(const std::string& fileName, MovieCatalog& catalog);
LoadResult loadRatings(const std::string& fileName, BipartiteGraph& graph);
LoadResult loadRatingRows(const std::string& fileName, std::vector<RatingRow>& rows,
                          const std::function<bool(int)>& keepUser = nullptr);

struct Query {
    RatingMap profile;
    int selfId = -1;
};

struct ScoredMovie {
    int movie = 0;
    double score = 0.0;
};
typedef std::vector<ScoredMovie> Ranking;

typedef Ranking (*Recommender)(const BipartiteGraph& graph, const Query& query, std::size_t n);

Query queryForUser(const BipartiteGraph& graph, int userId);
std::vector<int> movieIds(const Ranking& ranking);

double userMean(const RatingMap& ratings);
double userSimilarity(const RatingMap& first, const RatingMap& second);
std::vector<std::pair<int, double>> findSimilarUsers(const BipartiteGraph& graph, const Query& query, std::size_t k);
int findMostSimilarUser(const BipartiteGraph& graph, const Query& query);

Ranking recommendRandom(const BipartiteGraph& graph, const Query& query, std::size_t n);
Ranking recommendByDegree(const BipartiteGraph& graph, const Query& query, std::size_t n);
Ranking recommendMostSimilar(const BipartiteGraph& graph, const Query& query, std::size_t n);
Ranking MyRecommend(const BipartiteGraph& graph, const Query& query, std::size_t n);
Ranking recommendKnnRank(const BipartiteGraph& graph, const Query& query, std::size_t n);
Ranking recommendRP3beta(const BipartiteGraph& graph, const Query& query, std::size_t n);

#endif
