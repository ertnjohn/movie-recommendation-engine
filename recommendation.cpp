#include "graph.h"
#include <unordered_map>
#include <array>
#include <vector>
#include <algorithm>
#include <iostream>
#include <random> 
#include <chrono>    

// kullanicinin izledigi filmler
std::vector<int> watchedMovies(const BipartiteGraph & graph, int userID){
    const auto & adjacencyList = graph.getAdjacencyList();

    std::vector<int> watchedMovies;
    
    for (const auto& item : adjacencyList.at(userID)) {
        watchedMovies.push_back(item.first);
    }

    return watchedMovies;
}

// girilen 2 kullanicinin izledigi ortak filmler
std::vector<int> communMovies(const BipartiteGraph & graph, int id1, int id2){
    std::vector<int> WLid1 = watchedMovies(graph,id1);
    std::vector<int> WLid2 = watchedMovies(graph,id2);

    std::vector<int> commun;

    for( auto& movie : WLid1){
        if(is_inlist(WLid2,movie)) commun.push_back(movie);
    }

    return commun;
}

// kullanicinin izlemedigi filmler
std::vector<int> notWatchedMovies(const BipartiteGraph& graph, std::vector<int> movies, int userID) {
    std::vector<int> watched = watchedMovies(graph, userID);

    for (const auto& movie : watched) {
        movies.erase(std::remove(movies.begin(), movies.end(), movie), movies.end());        
    }

    return movies;
}

// kenar listesinde aranan film var mi
bool contains(const EdgeList& vec, int wanted){
    for(auto& item : vec){
        if(item.first == wanted) return true;
    }
    return false;
}

// listede aranan sey var mi
bool is_inlist(const std::vector<int>& list, int wanted){
    for(auto& item : list){
        if(item == wanted) return true;
    }
    return false;
}

// en cok ortak film izlenen kullanici
int findMostSimilarUser(const BipartiteGraph& graph, int userID) {
    const auto& adjacencyList = graph.getAdjacencyList();
    
    int mostSimilarUser = -1;
    int maxCommonMovies = 0;

    for (const auto& item : adjacencyList) {
        int otherUserID = item.first;

        if (otherUserID == userID) continue;

        std::vector<int> commonMovies = communMovies(graph, userID, otherUserID);

        if (commonMovies.size() > maxCommonMovies) {
            maxCommonMovies = commonMovies.size();
            mostSimilarUser = otherUserID;
        }
    }

    return mostSimilarUser;
}

// filmlerin dereceleri
std::unordered_map<int, int> findMovieDegree(const BipartiteGraph& graph, const std::vector<int>& movies) {
    std::unordered_map<int, int> movieDegrees;

    const auto& adjacencyList = graph.getAdjacencyList();

    for(const auto& item : adjacencyList){
        auto& edgeList = item.second;
        for( const auto& edge : edgeList){
            movieDegrees[edge.first]++;
        }
    }
    return movieDegrees;
}

// mutlak deger
double Abs(double a, double b){
    if((a - b) > 0) return a - b;
    else return b - a;
}

// kullanicinin filme verdigi puan
double givenRate(const BipartiteGraph& graph, int movieID, int userID){
    const auto& adjacencyList = graph.getAdjacencyList();

    for(const auto& item : adjacencyList.at(userID)){
        if(item.first == movieID) return item.second;
    }
}

double findSimilarityUsers(const BipartiteGraph& graph, int User1, int User2){
    std::vector<int> commun = communMovies(graph,User1,User2);

    if(commun.empty()) return 100.00;

    int count = 0;
    double weight = 0;

    for(const auto& movie : commun){
        double gr1 = givenRate(graph,movie,User1);
        double gr2 = givenRate(graph,movie,User2);
        weight += Abs(gr1,gr2);
        count++;
    }

    return weight / (count * count);
}

// agirlikli uzaklik bulma
std::unordered_map<int, double> dijkstra(const BipartiteGraph& graph, int userID) {
    const auto& adjacencyList = graph.getAdjacencyList();

    std::unordered_map<int, double> distances;

    for (const auto& node : adjacencyList) {
        distances[node.first] = std::numeric_limits<double>::infinity();
    }

    distances[userID] = 0.0;

    std::vector<int> unvisitedNodes;
    for (const auto& node : adjacencyList) {
        unvisitedNodes.push_back(node.first);
    }
    int i = 0;

    while (!unvisitedNodes.empty()) {

        int currentNode = -1;
        double currentDistance = std::numeric_limits<double>::infinity();
        for (int node : unvisitedNodes) {
            if (distances[node] < currentDistance) {
                currentDistance = distances[node];
                currentNode = node;
            }
        }
        std::cout<< i;
        i++;

        if (currentNode == -1) {
            break;
        }

        unvisitedNodes.erase(std::remove(unvisitedNodes.begin(), unvisitedNodes.end(), currentNode), unvisitedNodes.end());

        for (const auto& neighbor : adjacencyList.at(currentNode)) {
            int neighborNode = neighbor.first;
            double rating = neighbor.second;

            double edgeWeight = 1.0 / rating;

            double newDistance = distances[currentNode] + edgeWeight;

            if (newDistance < distances[neighborNode]) {
                distances[neighborNode] = newDistance;
            }
        }
    }

    return distances;
}

std::array<int, 3> recommendRandom(const BipartiteGraph& graph, const std::vector<int>& movies, int userID) {
    std::vector<int> notWatched = notWatchedMovies(graph, movies, userID);
    std::array<int, 3> arr = {-1, -1, -1};

    if (notWatched.size() < 3) {
        std::cerr << "Not enough movies to recommend." << std::endl;
        return arr;
    }

    std::mt19937 g(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::shuffle(notWatched.begin(), notWatched.end(), g);

    arr[0] = notWatched[0];
    arr[1] = notWatched[1];
    arr[2] = notWatched[2];

    return arr;
}

// 2. recommend function
std::array<int, 3> recommendByDegree(const BipartiteGraph& graph, const std::vector<int>& movies, int userID) {
    std::vector<int> notWatched = notWatchedMovies(graph, movies, userID);
    std::unordered_map<int, int> movieDegrees = findMovieDegree(graph, movies);
    std::array<int, 3> recommendedMovies = { -1, -1, -1 };
    
    for (int i = 0; i < 3; ++i) {
        int maxDegree = -1;
        int maxDegreeID = -1;

        for (const auto& movie : notWatched) {
            if (movieDegrees[movie] > maxDegree) {
                maxDegree = movieDegrees[movie];
                maxDegreeID = movie;
            }
        }

        recommendedMovies[i] = maxDegreeID;

        notWatched.erase(std::remove(notWatched.begin(), notWatched.end(), maxDegreeID), notWatched.end());
        movieDegrees.erase(maxDegreeID);
    }
    return recommendedMovies;
}

// 3. recommend function
std::array<int, 3> recommendMostSimilar(
    const BipartiteGraph& graph, 
    const std::vector<int>& movies, 
    int userID) {
    
    int mostSimilarUser = findMostSimilarUser(graph, userID);

    const auto& adjacencyList = graph.getAdjacencyList();

    const auto& watched = watchedMovies(graph,userID);

    const auto& similarUserEdgeList = adjacencyList.at(mostSimilarUser);

    EdgeList similarUserNotWatched;

    for(auto& item : similarUserEdgeList){
        if(is_inlist(watched,item.first)) continue;
        similarUserNotWatched.push_back(item);
    }

    std::array<int, 3> recommendations = {-1 , -1 , -1};
    
    int i = 0;
    while(i < 3){
        double maxRated = -1.0;
        int maxRatedUser = 0;
        for(auto& edge : similarUserNotWatched){
            double commonRate = edge.second;
            if(commonRate > maxRated){
                maxRated = commonRate;
                maxRatedUser = edge.first;       
            }
        }
        for(auto& temp : similarUserNotWatched){
            if(temp.first == maxRatedUser){
                similarUserNotWatched.erase(std::remove(
                similarUserNotWatched.begin(),
                similarUserNotWatched.end(), temp),
                similarUserNotWatched.end());
                break;
            }
        }
        recommendations[i] = maxRatedUser;
        i++;
    }

    return recommendations;
}

// 4. recommend function
std::array<int, 3> recommendClosestMovies(const BipartiteGraph& graph, const std::vector<int>& movies, int userID) {
    const auto& notWatched = notWatchedMovies(graph,movies,userID);
    const auto& distances = dijkstra(graph,userID);
    EdgeList movieDistances;

    for (const auto& movie : notWatched) {
        if (distances.find(movie) != distances.end()) {
            movieDistances.emplace_back(movie, distances.at(movie));
        }
    }

     std::array<int, 3> recommendations = { -1, -1, -1 };

    for (size_t i = 0; i < 3; ++i) {
        double minDistance = 100;
        int minIndex = -1;

        for (int j = 0; j < movieDistances.size(); ++j) {
            if (movieDistances[j].second < minDistance) {
                minDistance = movieDistances[j].second;
                minIndex = j;
            }
        }

        if (minIndex != -1) {
            recommendations[i] = movieDistances[minIndex].first;
            movieDistances.erase(movieDistances.begin() + minIndex); // Seçilen filmi çıkar
        }
    }

    return recommendations;
}

// 5. recommend function
std::array<int, 3> MyRecommend(const BipartiteGraph& graph, int user) {
    const auto& adjacencyList = graph.getAdjacencyList();

    double minDistance = 5;
    int minDistanceID = -1;

    bool control = false;
    int i = 0;
    int m1 = 0;
    int m2 = 0;
    while (i < 2) {
        for (const auto& ID : adjacencyList) {
            int id = ID.first;
            if (control && (id == m1)) continue;
            if (id == user) continue;
            double current = findSimilarityUsers(graph, user, id);
            if (current < minDistance) {
                minDistance = current;
                minDistanceID = id;
            }
        }
        if (control == false) {
            m1 = minDistanceID;
            minDistance = 5;
            minDistanceID = -1;
            control = true;
            i++;
            continue;
        }
        m2 = minDistanceID;
        i++;
    }

    std::vector<int> communM1M2 = communMovies(graph, m1, m2);

    std::vector<int> userWatched = watchedMovies(graph, user);
    for (const auto& movie : userWatched) {
        communM1M2.erase(std::remove(communM1M2.begin(), communM1M2.end(), movie), communM1M2.end());
    }

    std::vector<std::pair<int, double>> highRatedMovies;
    for (const auto& mov : communM1M2) {
        double ratingM1 = givenRate(graph, mov, m1);
        double ratingM2 = givenRate(graph, mov, m2);
        if ((ratingM1 + ratingM2) > 8) {
            highRatedMovies.emplace_back(mov, ratingM1 + ratingM2);
        }
    }

    std::array<int, 3> recommendations = {-1, -1, -1};

    for (int k = 0; k < 3; ++k) {
        double maxRating = -1;
        int maxID = -1;
        int maxIndex = -1;

        for (size_t i = 0; i < highRatedMovies.size(); ++i) {
            if (highRatedMovies[i].second > maxRating) {
                maxRating = highRatedMovies[i].second;
                maxID = highRatedMovies[i].first;
                maxIndex = i;
            }
        }

        if (maxID != -1) {
            recommendations[k] = maxID;

            if (maxIndex != -1) {
                highRatedMovies.erase(highRatedMovies.begin() + maxIndex);
            }
        }
    }

    if (highRatedMovies.size() < 3) {
        std::vector<int> allMovies;
        std::vector<int> moviesM1 = watchedMovies(graph, m1);
        std::vector<int> moviesM2 = watchedMovies(graph, m2);

        allMovies.insert(allMovies.end(), moviesM1.begin(), moviesM1.end());
        allMovies.insert(allMovies.end(), moviesM2.begin(), moviesM2.end());

        for (const auto& movie : userWatched) {
            allMovies.erase(std::remove(allMovies.begin(), allMovies.end(), movie), allMovies.end());
        }

        std::vector<int> additionalRecommendations;
        for (const auto& movie : allMovies) {
            double ratingM1 = givenRate(graph, movie, m1);
            double ratingM2 = givenRate(graph, movie, m2);
            if (ratingM1 > 4 || ratingM2 > 4) {
                additionalRecommendations.push_back(movie);
            }
        }

        size_t index = highRatedMovies.size();
        for (size_t i = 0; i < additionalRecommendations.size() && index < 3; ++i, ++index) {
            recommendations[index] = additionalRecommendations[i];
        }
    }

    return recommendations;
}