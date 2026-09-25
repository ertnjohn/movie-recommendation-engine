#include <algorithm>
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
    double s = userSimilarity(graph.moviesOf(1), graph.moviesOf(2));
    CHECK(s >= -1.0 && s <= 1.0);
    CHECK(std::fabs(s - userSimilarity(graph.moviesOf(2), graph.moviesOf(1))) < 1e-12);

    Query query = queryForUser(graph, 1);
    auto similar = findSimilarUsers(graph, query, 10);
    CHECK(!similar.empty());
    for (std::size_t i = 0; i < similar.size(); ++i) {
        CHECK(similar[i].first != 1);
        CHECK(similar[i].second > 0.0);
        if (i > 0) CHECK(similar[i - 1].second >= similar[i].second);
    }
    CHECK(findMostSimilarUser(graph, query) == similar[0].first);
}

const Recommender kMethods[] = {recommendRandom, recommendByDegree, recommendMostSimilar,
                                MyRecommend,     recommendKnnRank,  recommendRP3beta};

bool sortedByScore(const Ranking& ranking) {
    for (std::size_t i = 1; i < ranking.size(); ++i) {
        if (ranking[i - 1].score < ranking[i].score) return false;
    }
    return true;
}

bool distinctKnownMovies(const BipartiteGraph& graph, const Ranking& ranking) {
    std::set<int> unique;
    for (const ScoredMovie& item : ranking) {
        if (!graph.hasMovie(item.movie) || !unique.insert(item.movie).second) return false;
    }
    return true;
}

Query smallProfile(const BipartiteGraph& graph, int user, std::size_t size, int selfId) {
    std::vector<int> movies;
    for (const auto& item : graph.moviesOf(user)) movies.push_back(item.first);
    std::sort(movies.begin(), movies.end());
    movies.resize(std::min(size, movies.size()));
    Query query;
    for (int movie : movies) query.profile[movie] = graph.moviesOf(user).at(movie);
    query.selfId = selfId;
    return query;
}

void testRecommenders(const BipartiteGraph& graph) {
    for (int user : {1, 2, 50, 300, 626}) {
        Query query = queryForUser(graph, user);
        for (Recommender method : kMethods) {
            Ranking recs = method(graph, query, 5);
            CHECK(recs.size() == 5);
            CHECK(distinctKnownMovies(graph, recs));
            CHECK(sortedByScore(recs));
            for (const ScoredMovie& item : recs) CHECK(!graph.moviesOf(user).count(item.movie));
        }
    }

    int user = 1;
    std::size_t best = 0;
    for (const auto& item : graph.movies()) {
        if (!graph.moviesOf(user).count(item.first)) best = std::max(best, item.second.size());
    }
    CHECK(graph.usersOf(recommendByDegree(graph, queryForUser(graph, user), 1).at(0).movie).size() == best);

    std::vector<int> ids = movieIds(recommendByDegree(graph, queryForUser(graph, user), 3));
    CHECK(ids.size() == 3);
}

void testSelfIsIgnored(const BipartiteGraph& graph) {
    Query withoutSelf;
    withoutSelf.profile = graph.moviesOf(1);
    CHECK(findMostSimilarUser(graph, withoutSelf) == 1);

    Query withSelf = withoutSelf;
    withSelf.selfId = 1;
    CHECK(findMostSimilarUser(graph, withSelf) != 1);
}

void testProfileQueries(const BipartiteGraph& graph) {
    Query visitor = smallProfile(graph, 1, 8, -1);
    Query hidden = smallProfile(graph, 1, 8, 1);
    CHECK(visitor.profile.size() == 8);

    for (Recommender method : kMethods) {
        Ranking forVisitor = method(graph, visitor, 10);
        CHECK(!forVisitor.empty());
        CHECK(forVisitor.size() <= 10);
        CHECK(distinctKnownMovies(graph, forVisitor));
        CHECK(sortedByScore(forVisitor));
        bool skipsProfile = true;
        for (const ScoredMovie& item : forVisitor) {
            if (visitor.profile.count(item.movie)) skipsProfile = false;
        }
        CHECK(skipsProfile);

        Ranking forHidden = method(graph, hidden, 10);
        CHECK(!forHidden.empty());
        bool skipsAllOwn = true;
        for (const ScoredMovie& item : forHidden) {
            if (graph.moviesOf(1).count(item.movie)) skipsAllOwn = false;
        }
        CHECK(skipsAllOwn);
    }

    Query unknown = smallProfile(graph, 2, 5, -1);
    unknown.profile[999999999] = 5.0;
    for (Recommender method : kMethods) {
        Ranking recs = method(graph, unknown, 5);
        CHECK(distinctKnownMovies(graph, recs));
        CHECK(!recs.empty());
    }

    Query empty;
    CHECK(recommendByDegree(graph, empty, 3).size() == 3);
    CHECK(recommendKnnRank(graph, empty, 3).empty());
    CHECK(recommendRP3beta(graph, empty, 3).empty());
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
    testSelfIsIgnored(graph);
    testProfileQueries(graph);

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
