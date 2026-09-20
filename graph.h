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
    std::size_t edgeCount = 0;

public:
    void addEdge(int userId, int movieId, double rating) {
        bool isNew = userEdges[userId].insert_or_assign(movieId, rating).second;
        movieEdges[movieId][userId] = rating;
        if (isNew) edgeCount++;
    }

    bool hasUser(int userId) const { return userEdges.count(userId) > 0; }
    bool hasMovie(int movieId) const { return movieEdges.count(movieId) > 0; }

    const RatingMap& moviesOf(int userId) const { return userEdges.at(userId); }
    const RatingMap& usersOf(int movieId) const { return movieEdges.at(movieId); }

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

double userMean(const RatingMap& ratings);
double userSimilarity(const BipartiteGraph& graph, int user1, int user2);
std::vector<std::pair<int, double>> findSimilarUsers(const BipartiteGraph& graph, int userID, std::size_t k);
int findMostSimilarUser(const BipartiteGraph& graph, int userID);

std::vector<int> recommendRandom(const BipartiteGraph& graph, int userID, std::size_t n);
std::vector<int> recommendByDegree(const BipartiteGraph& graph, int userID, std::size_t n);
std::vector<int> recommendMostSimilar(const BipartiteGraph& graph, int userID, std::size_t n);
std::vector<int> MyRecommend(const BipartiteGraph& graph, int userID, std::size_t n);
std::vector<int> recommendKnnRank(const BipartiteGraph& graph, int userID, std::size_t n);
std::vector<int> recommendRP3beta(const BipartiteGraph& graph, int userID, std::size_t n);

#endif
