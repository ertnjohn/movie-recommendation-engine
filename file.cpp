#include <iostream> 
#include <fstream>
#include <sstream>  
#include <vector> 
#include <string> 
#include <cstdlib> 
#include <cstring>

#include "graph.h"

void addEdgesFromCSV(BipartiteGraph& graph, const std::string& fileName) {
    FILE* file = fopen(fileName.c_str(), "r");

    char buffer[64];
    int userId, movieId;
    double rating;

    fgets(buffer, sizeof(buffer), file);

    while (fgets(buffer, sizeof(buffer), file)) {
        sscanf(buffer, "%d,%d,%lf",&movieId, &userId, &rating);
        graph.addEdge(userId, movieId, rating);
    }

    fclose(file);
}

std::vector<int> readMoviesFromCSV(const std::string& fileName) {
    FILE* file = fopen(fileName.c_str(), "r");
    std::vector<int> list;

    char buffer[64];
    int value;

    if (fgets(buffer, sizeof(buffer), file) == nullptr) {
        std::cerr << "Error: File is empty or cannot read header" << std::endl;
        fclose(file);
        return {};
    }

    while (fgets(buffer, sizeof(buffer), file)) {
        char* token = strtok(buffer, ",");
        if (token != nullptr) {
            value = atoi(token);
            list.push_back(value);
        }
    }

    fclose(file);
    return list;
}
