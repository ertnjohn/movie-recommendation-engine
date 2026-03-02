#include <iostream>
#include <vector>
#include <string>
#include <array>   
#include "graph.h"

int main() {
    BipartiteGraph graph;

    std::vector<int> movies = readMoviesFromCSV("movies.csv");
    addEdgesFromCSV(graph, "ratings.csv");

    int userID;
    std::cout << "Enter user ID: ";
    std::cin >> userID;

    while (true){
        std::cout << "\nSelect a recommendation method:\n";
        std::cout << "0. Exit\n"; // Çıkış seçeneği
        std::cout << "1. Random Recommendation\n";
        std::cout << "2. Recommendation by Degree\n";
        std::cout << "3. Recommendation by Most Similar User\n";
        std::cout << "4. Recommendation by Closest Weighted Distance\n";
        std::cout << "5. Custom Recommendation (MyRecommend)\n";

        int method;
        std::cin >> method;

        if (method == 0) { 
            std::cout << "Exiting..." << std::endl;
            break;
        }

        std::array<int, 3> recommendations = {-1, -1, -1};

        switch (method) {
            case 1:
                recommendations = recommendRandom(graph, movies, userID);
                break;
            case 2:
                recommendations = recommendByDegree(graph, movies, userID);
                break;
            case 3:
                recommendations = recommendMostSimilar(graph, movies, userID);
                break;
            case 4:
                recommendations = recommendClosestMovies(graph, movies, userID);
                break;
            case 5:
                recommendations = MyRecommend(graph, userID);
                break;
            default:
                std::cout << "Invalid method selection. Please try again." << std::endl;
                continue;
        }

        std::cout << "\nRecommended Movies: ";
        for (int movie : recommendations) {
            if (movie != -1) {
                std::cout << movie << " ";
            }
        }
        std::cout << std::endl;
    }

    return 0;
}