#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include "../graph.h"

namespace {

int failures = 0;
int checks = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        checks++;                                                                \
        if (!(cond)) {                                                           \
            failures++;                                                          \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                        \
    } while (0)

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> fields;
    CHECK(splitCsvLine(line, fields));
    return fields;
}

void testCsvSplit() {
    CHECK((split("1,Toy Story (1995),Comedy") == std::vector<std::string>{"1", "Toy Story (1995)", "Comedy"}));
    CHECK((split("29,\"City of Lost Children, The (1995)\",Drama") ==
           std::vector<std::string>{"29", "City of Lost Children, The (1995)", "Drama"}));
    CHECK((split("51372,\"\"\"Great Performances\"\" Cats (1998)\",Musical") ==
           std::vector<std::string>{"51372", "\"Great Performances\" Cats (1998)", "Musical"}));
    CHECK((split("1,2,3\r") == std::vector<std::string>{"1", "2", "3"}));
    CHECK((split(",,") == std::vector<std::string>{"", "", ""}));
    std::vector<std::string> fields;
    CHECK(!splitCsvLine("1,\"broken,2", fields));
}

void testLoadMovies(MovieCatalog& catalog) {
    LoadResult result = loadMovies("movies.csv", catalog);
    CHECK(result.ok);
    CHECK(result.skipped == 0);
    CHECK(result.loaded == 87585);
    CHECK(catalog.size() == 87585);

    CHECK(catalog.at(1).title == "Toy Story (1995)");
    CHECK(catalog.at(1).year == 1995);
    CHECK((catalog.at(1).genres == std::vector<std::string>{"Adventure", "Animation", "Children", "Comedy", "Fantasy"}));
    CHECK(catalog.at(29).title == "City of Lost Children, The (Cit\xc3\xa9 des enfants perdus, La) (1995)");
    CHECK(catalog.at(51372).title == "\"Great Performances\" Cats (1998)");
    CHECK(catalog.at(83773).genres.empty());
    CHECK(catalog.at(25936).title == "Babe Ruth Story, The (1948)");
    CHECK(catalog.at(25936).year == 1948);
    CHECK(catalog.at(292757).title == "Race to the Summit (2023)");

    LoadResult missing = loadMovies("no_such_file.csv", catalog);
    CHECK(!missing.ok);
}

void testLoadRatings(BipartiteGraph& graph) {
    LoadResult result = loadRatings("ratings_sample.csv", graph);
    CHECK(result.ok);
    CHECK(result.skipped == 0);
    CHECK(result.loaded == 100000);
    CHECK(graph.edges() == 100000);
    CHECK(graph.users().size() == 626);
    CHECK(graph.movies().size() == 10225);

    CHECK(graph.hasUser(1));
    CHECK(graph.moviesOf(1).at(17) == 4.0);
    CHECK(graph.usersOf(17).at(1) == 4.0);
    CHECK(!graph.hasUser(999999));

    LoadResult missing = loadRatings("no_such_file.csv", graph);
    CHECK(!missing.ok);
}

void testLoadRatingRows(const BipartiteGraph& graph) {
    std::vector<RatingRow> rows;
    LoadResult result = loadRatingRows("ratings_sample.csv", rows);
    CHECK(result.ok);
    CHECK(result.skipped == 0);
    CHECK(rows.size() == 100000);
    CHECK(rows[0].user == 1);
    CHECK(rows[0].movie == 17);
    CHECK(rows[0].rating == 4.0f);
    CHECK(rows[0].time == 944249077);
    bool allDated = true;
    for (const RatingRow& row : rows) {
        if (row.time <= 0) allDated = false;
    }
    CHECK(allDated);

    std::vector<RatingRow> userOne;
    CHECK(loadRatingRows("ratings_sample.csv", userOne, [](int user) { return user == 1; }).ok);
    CHECK(userOne.size() == graph.moviesOf(1).size());
    bool onlyUserOne = true;
    for (const RatingRow& row : userOne) {
        if (row.user != 1) onlyUserOne = false;
    }
    CHECK(onlyUserOne);

    const char* undatedFile = "test_undated_ratings.csv";
    {
        std::ofstream out(undatedFile);
        out << "movieId,rating,userId\n42,3.5,7\n";
    }
    std::vector<RatingRow> undated;
    CHECK(loadRatingRows(undatedFile, undated).ok);
    std::remove(undatedFile);
    CHECK(undated.size() == 1);
    if (undated.size() == 1) {
        CHECK(undated[0].user == 7);
        CHECK(undated[0].movie == 42);
        CHECK(undated[0].rating == 3.5f);
        CHECK(undated[0].time == 0);
    }
}

void testSimilarity(const BipartiteGraph& graph) {
    double s = userSimilarity(graph, 1, 2);
    CHECK(s >= -1.0 && s <= 1.0);
    CHECK(std::fabs(s - userSimilarity(graph, 2, 1)) < 1e-12);

    auto similar = findSimilarUsers(graph, 1, 10);
    CHECK(!similar.empty());
    for (std::size_t i = 0; i < similar.size(); ++i) {
        CHECK(similar[i].first != 1);
        CHECK(similar[i].second > 0.0);
        if (i > 0) CHECK(similar[i - 1].second >= similar[i].second);
    }
    CHECK(findMostSimilarUser(graph, 1) == similar[0].first);
}

void testRecommenders(const BipartiteGraph& graph) {
    typedef std::vector<int> (*Method)(const BipartiteGraph&, int, std::size_t);
    const Method methods[] = {recommendRandom, recommendByDegree, recommendMostSimilar,
                              MyRecommend, recommendKnnRank, recommendRP3beta};

    for (int user : {1, 2, 50, 300, 626}) {
        for (Method method : methods) {
            std::vector<int> recs = method(graph, user, 5);
            CHECK(recs.size() == 5);
            std::set<int> unique(recs.begin(), recs.end());
            CHECK(unique.size() == recs.size());
            for (int movie : recs) {
                CHECK(graph.hasMovie(movie));
                CHECK(!graph.moviesOf(user).count(movie));
            }
        }
    }

    int user = 1;
    std::size_t best = 0;
    for (const auto& item : graph.movies()) {
        if (!graph.moviesOf(user).count(item.first)) best = std::max(best, item.second.size());
    }
    CHECK(graph.usersOf(recommendByDegree(graph, user, 1).at(0)).size() == best);
}

}

int main() {
    MovieCatalog catalog;
    BipartiteGraph graph;

    testCsvSplit();
    testLoadMovies(catalog);
    testLoadRatings(graph);
    testLoadRatingRows(graph);
    testSimilarity(graph);
    testRecommenders(graph);

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
