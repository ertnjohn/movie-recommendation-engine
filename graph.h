#ifndef GRAPH_H
#define GRAPH_H

#include <unordered_map> 
#include <vector>
#include <utility>
#include <string> 
#include <array>    

typedef std::pair<int, double> Edge;  
typedef std::vector<Edge> EdgeList;

class BipartiteGraph {
private:
    std::unordered_map<int, EdgeList> adjacencyList; 

public:
    BipartiteGraph() {}
    ~BipartiteGraph() {}

    void addEdge(int userId, int movieId, double rating) {
        adjacencyList[userId].emplace_back(movieId, rating);
    }

    const std::unordered_map<int, EdgeList>& getAdjacencyList() const {
        return adjacencyList;
    }
};

std::vector<int> watchedMovies(const BipartiteGraph & graph, int userID);
std::vector<int> communMovies(const BipartiteGraph & graph, int id1, int id2);
std::vector<int> notWatchedMovies(const BipartiteGraph& graph, std::vector<int> movies, int userID);
bool contains(const EdgeList& vec, int wanted);
bool is_inlist(const std::vector<int>& list, int wanted);
int findMostSimilarUser(const BipartiteGraph& graph, int userID);
std::unordered_map<int, int> findMovieDegree(const BipartiteGraph& graph, const std::vector<int>& movies);
double Abs(double a, double b);
double givenRate(const BipartiteGraph& graph, int movieID, int userID);
double findSimilarityUsers(const BipartiteGraph& graph, int User1, int User2);
std::unordered_map<int, double> dijkstra(const BipartiteGraph& graph, int userID);
std::array<int, 3> recommendRandom(const BipartiteGraph& graph, const std::vector<int>& movies, int userID);
std::array<int, 3> recommendByDegree(const BipartiteGraph& graph, const std::vector<int>& movies, int userID);
std::array<int, 3> recommendMostSimilar(const BipartiteGraph& graph, const std::vector<int>& movies, int userID);
std::array<int, 3> recommendClosestMovies(const BipartiteGraph& graph, const std::vector<int>& movies, int userID);
std::array<int, 3> MyRecommend(const BipartiteGraph& graph, int user);
void addEdgesFromCSV(BipartiteGraph& graph, const std::string& fileName);
std::vector<int> readMoviesFromCSV(const std::string& fileName);

#endif
