#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "graph.h"

namespace {

const std::size_t kRecommendCount = 3;

bool fileExists(const std::string& name) {
    std::ifstream f(name);
    return f.good();
}

bool readInt(const std::string& prompt, int& value) {
    while (true) {
        std::cout << prompt;
        if (std::cin >> value) return true;
        if (std::cin.eof()) return false;
        std::cout << "Please enter a number.\n";
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
}

bool readUser(const BipartiteGraph& graph, int& userID) {
    while (readInt("\nEnter user ID: ", userID)) {
        if (graph.hasUser(userID)) {
            const RatingMap& ratings = graph.moviesOf(userID);
            std::cout << "User " << userID << " rated " << ratings.size() << " movies (average "
                      << std::fixed << std::setprecision(2) << userMean(ratings) << ").\n";
            return true;
        }
        std::cout << "User " << userID << " not found in the ratings file.\n";
    }
    return false;
}

void printRecommendations(const Ranking& ranking, const MovieCatalog& catalog) {
    std::vector<int> movies = movieIds(ranking);
    if (movies.empty()) {
        std::cout << "\nNo recommendation could be made with this method for this user.\n";
        return;
    }
    std::cout << "\nRecommended Movies:\n";
    for (std::size_t i = 0; i < movies.size(); ++i) {
        auto found = catalog.find(movies[i]);
        std::string title = found != catalog.end() ? found->second.title : "(not in movies file)";
        std::cout << "  " << (i + 1) << ". " << title << "  [id " << movies[i] << "]\n";
    }
}

}

int main(int argc, char* argv[]) {
    std::string ratingsFile = argc > 1 ? argv[1] : (fileExists("ratings.csv") ? "ratings.csv" : "ratings_sample.csv");
    std::string moviesFile = argc > 2 ? argv[2] : "movies.csv";

    MovieCatalog catalog;
    LoadResult movies = loadMovies(moviesFile, catalog);
    if (!movies.ok) {
        std::cerr << "Error: " << movies.error << "\n";
        return 1;
    }

    BipartiteGraph graph;
    LoadResult ratings = loadRatings(ratingsFile, graph);
    if (!ratings.ok) {
        std::cerr << "Error: " << ratings.error << "\n";
        return 1;
    }

    std::size_t unknownMovies = 0;
    for (const auto& item : graph.movies()) {
        if (!catalog.count(item.first)) unknownMovies++;
    }

    std::cout << "Loaded " << movies.loaded << " movies from " << moviesFile;
    if (movies.skipped) std::cout << " (" << movies.skipped << " bad lines skipped)";
    std::cout << "\nLoaded " << graph.edges() << " ratings by " << graph.users().size() << " users on "
              << graph.movies().size() << " movies from " << ratingsFile;
    if (ratings.skipped) std::cout << " (" << ratings.skipped << " bad lines skipped)";
    std::cout << "\n";
    if (unknownMovies) std::cout << "Warning: " << unknownMovies << " rated movies are not in " << moviesFile << "\n";

    int userID = 0;
    if (!readUser(graph, userID)) return 0;

    while (true) {
        std::cout << "\nSelect a recommendation method for user " << userID << ":\n";
        std::cout << "0. Exit\n";
        std::cout << "1. Random Recommendation\n";
        std::cout << "2. Recommendation by Degree (most rated)\n";
        std::cout << "3. Recommendation by Most Similar User\n";
        std::cout << "4. k Nearest Neighbors (rating prediction)\n";
        std::cout << "5. k Nearest Neighbors (ranking)\n";
        std::cout << "6. Random Walk (RP3beta)\n";
        std::cout << "7. Change user\n";

        int method = 0;
        if (!readInt("> ", method) || method == 0) {
            std::cout << "Exiting..." << std::endl;
            break;
        }

        Query query = queryForUser(graph, userID);
        Ranking recommendations;
        switch (method) {
            case 1: recommendations = recommendRandom(graph, query, kRecommendCount); break;
            case 2: recommendations = recommendByDegree(graph, query, kRecommendCount); break;
            case 3: recommendations = recommendMostSimilar(graph, query, kRecommendCount); break;
            case 4: recommendations = MyRecommend(graph, query, kRecommendCount); break;
            case 5: recommendations = recommendKnnRank(graph, query, kRecommendCount); break;
            case 6: recommendations = recommendRP3beta(graph, query, kRecommendCount); break;
            case 7:
                if (!readUser(graph, userID)) return 0;
                continue;
            default:
                std::cout << "Invalid method selection. Please try again." << std::endl;
                continue;
        }
        printRecommendations(recommendations, catalog);
    }

    return 0;
}
