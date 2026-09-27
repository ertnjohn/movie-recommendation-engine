#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "dataset.h"
#include "graph.h"

namespace {

struct Options {
    std::string ratings = "data/ml-32m/ratings.csv";
    std::string movies = "data/ml-32m/movies.csv";
    std::string infoEnd;
    std::string labelEnd;
    std::string out;
    std::size_t top = 50;
    std::size_t minProfile = 5;
    std::size_t maxProfile = 30;
    unsigned seed = 42;
    std::size_t maxUsers = 0;
    unsigned threads = 0;
};

struct Source {
    const char* name;
    Recommender method;
    bool writeScore;
};

const Source kSources[] = {
    {"pop", recommendByDegree, false},
    {"sim", recommendMostSimilar, false},
    {"knn", MyRecommend, true},
    {"knnr", recommendKnnRank, true},
    {"rp3", recommendRP3beta, true},
};
const std::size_t kSourceCount = sizeof(kSources) / sizeof(kSources[0]);

struct CandidateRow {
    double score[kSourceCount] = {};
    std::size_t rank[kSourceCount] = {};
};

struct UserOutput {
    std::string rows;
    std::string summary;
    std::size_t rowCount = 0;
    std::size_t hits = 0;
};

bool parseArgs(int argc, char* argv[], Options& options) {
    for (int i = 1; i + 1 < argc; i += 2) {
        std::string key = argv[i];
        std::string value = argv[i + 1];
        if (key == "--ratings") options.ratings = value;
        else if (key == "--movies") options.movies = value;
        else if (key == "--info-end") options.infoEnd = value;
        else if (key == "--label-end") options.labelEnd = value;
        else if (key == "--out") options.out = value;
        else if (key == "--top") options.top = std::stoul(value);
        else if (key == "--min-profile") options.minProfile = std::stoul(value);
        else if (key == "--max-profile") options.maxProfile = std::stoul(value);
        else if (key == "--seed") options.seed = static_cast<unsigned>(std::stoul(value));
        else if (key == "--max-users") options.maxUsers = std::stoul(value);
        else if (key == "--threads") options.threads = static_cast<unsigned>(std::stoul(value));
        else {
            std::cerr << "Unknown option " << key << "\n";
            return false;
        }
    }
    if (argc % 2 == 0) {
        std::cerr << "Every option needs a value\n";
        return false;
    }
    if (options.infoEnd.empty() || options.labelEnd.empty() || options.out.empty()) {
        std::cerr << "Usage: features --info-end YYYY-MM-DD --label-end YYYY-MM-DD --out FILE.csv [--ratings FILE]"
                     " [--movies FILE] [--top 50] [--min-profile 5] [--max-profile 30] [--seed 42]"
                     " [--max-users N] [--threads N]\n";
        return false;
    }
    if (options.minProfile == 0 || options.minProfile > options.maxProfile) {
        std::cerr << "Need 0 < min-profile <= max-profile\n";
        return false;
    }
    return true;
}

std::string number(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    return buffer;
}

std::size_t profileSize(const Options& options, int user, std::size_t available) {
    std::mt19937 generator(options.seed * 2654435761u + static_cast<unsigned>(user));
    std::uniform_int_distribution<std::size_t> pick(options.minProfile, options.maxProfile);
    return std::min(pick(generator), available);
}

double genreMatch(const MovieCatalog& catalog, const std::vector<const Movie*>& liked, int movie, bool& known) {
    known = false;
    auto found = catalog.find(movie);
    if (liked.empty() || found == catalog.end() || found->second.genres.empty()) return 0.0;
    known = true;
    const std::vector<std::string>& genres = found->second.genres;
    std::size_t matches = 0;
    for (const Movie* other : liked) {
        for (const std::string& genre : other->genres) {
            if (std::find(genres.begin(), genres.end(), genre) != genres.end()) {
                matches++;
                break;
            }
        }
    }
    return static_cast<double>(matches) / static_cast<double>(liked.size());
}

UserOutput buildUser(const TimeSplit& split, const MovieCatalog& catalog, const Options& options, int user,
                     int infoYear) {
    UserOutput output;
    std::size_t available = historySize(split, user);
    Query query = lastRatings(split, user, profileSize(options, user, available));

    std::map<int, CandidateRow> candidates;
    for (std::size_t s = 0; s < kSourceCount; ++s) {
        Ranking ranking = kSources[s].method(split.graph, query, options.top);
        for (std::size_t i = 0; i < ranking.size(); ++i) {
            CandidateRow& row = candidates[ranking[i].movie];
            row.score[s] = ranking[i].score;
            row.rank[s] = i + 1;
        }
    }

    double profileMean = userMean(query.profile);
    std::vector<const Movie*> liked;
    for (const auto& item : query.profile) {
        auto found = catalog.find(item.first);
        if (item.second >= 4.0 && found != catalog.end()) liked.push_back(&found->second);
    }

    const std::unordered_set<int>& targets = split.targets.at(user);
    std::size_t hits = 0;
    std::string prefix = std::to_string(user) + ",";
    std::string userPart = std::to_string(query.profile.size()) + "," + number(profileMean);

    for (const auto& item : candidates) {
        int movie = item.first;
        const CandidateRow& row = item.second;
        std::string line = prefix + std::to_string(movie) + "," + userPart;
        for (std::size_t s = 0; s < kSourceCount; ++s) {
            bool present = row.rank[s] > 0;
            if (kSources[s].writeScore) line += "," + (present ? number(row.score[s]) : std::string());
            line += "," + (present ? std::to_string(row.rank[s]) : std::string());
        }
        const MovieStats& stats = split.movieStats.at(movie);
        line += "," + std::to_string(stats.count) + "," + number(stats.mean) + "," + std::to_string(stats.recent);

        auto found = catalog.find(movie);
        bool hasYear = found != catalog.end() && found->second.year > 0;
        line += "," + (hasYear ? std::to_string(infoYear - found->second.year) : std::string());

        bool known = false;
        double match = genreMatch(catalog, liked, movie, known);
        line += "," + (known ? number(match) : std::string());

        bool label = targets.count(movie) > 0;
        if (label) hits++;
        line += label ? ",1\n" : ",0\n";
        output.rows += line;
        output.rowCount++;
    }

    std::size_t unseen = split.graph.movies().size() - split.graph.moviesOf(user).size();
    output.summary = std::to_string(user) + "," + std::to_string(query.profile.size()) + "," +
                     std::to_string(available) + "," + std::to_string(targets.size()) + "," +
                     std::to_string(hits) + "," + std::to_string(candidates.size()) + "," +
                     std::to_string(unseen) + "\n";
    output.hits = hits;
    return output;
}

std::string header() {
    std::string line = "user,movie,user_count,user_mean";
    for (const Source& source : kSources) {
        if (source.writeScore) line += std::string(",") + source.name + "_score";
        line += std::string(",") + source.name + "_rank";
    }
    return line + ",movie_count,movie_mean,movie_recent,movie_age,genre_match,label\n";
}

std::string summaryPath(const std::string& out) {
    std::filesystem::path path(out);
    return (path.parent_path() / (path.stem().string() + "_users.csv")).string();
}

double secondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}

int main(int argc, char* argv[]) {
    Options options;
    if (!parseArgs(argc, argv, options)) return 1;

    long long infoEnd = 0, labelEnd = 0;
    if (!parseDate(options.infoEnd, infoEnd) || !parseDate(options.labelEnd, labelEnd) || labelEnd <= infoEnd) {
        std::cerr << "Dates must be YYYY-MM-DD and info-end must be before label-end\n";
        return 1;
    }
    int infoYear = std::stoi(options.infoEnd.substr(0, 4));
    auto start = std::chrono::steady_clock::now();

    MovieCatalog catalog;
    LoadResult movies = loadMovies(options.movies, catalog);
    if (!movies.ok) {
        std::cerr << "Error: " << movies.error << "\n";
        return 1;
    }

    std::vector<RatingRow> rows;
    LoadResult ratings = loadRatingRows(options.ratings, rows);
    if (!ratings.ok) {
        std::cerr << "Error: " << ratings.error << "\n";
        return 1;
    }
    std::cerr << "Loaded " << rows.size() << " ratings in " << number(secondsSince(start)) << " s\n";

    TimeSplit split = makeTimeSplit(std::move(rows), infoEnd, labelEnd);
    std::cerr << "Info period: " << split.graph.edges() << " ratings, " << split.graph.users().size() << " users, "
              << split.graph.movies().size() << " movies; users with targets: " << split.targets.size() << "\n";

    std::vector<int> users;
    std::size_t tooShort = 0, noHistory = 0;
    for (const auto& item : split.targets) {
        std::size_t size = historySize(split, item.first);
        if (size == 0) noHistory++;
        else if (size < options.minProfile) tooShort++;
        else users.push_back(item.first);
    }
    std::sort(users.begin(), users.end());
    if (options.maxUsers > 0 && users.size() > options.maxUsers) {
        std::mt19937 generator(options.seed);
        std::shuffle(users.begin(), users.end(), generator);
        users.resize(options.maxUsers);
        std::sort(users.begin(), users.end());
    }
    std::cerr << "Eligible users: " << users.size() << " (skipped: " << noHistory << " with no history, " << tooShort
              << " with fewer than " << options.minProfile << " ratings)\n";

    unsigned threadCount = options.threads ? options.threads : std::max(1u, std::thread::hardware_concurrency());
    std::vector<UserOutput> outputs(users.size());
    std::atomic<std::size_t> next{0};
    std::atomic<std::size_t> done{0};
    auto work = [&]() {
        while (true) {
            std::size_t i = next.fetch_add(1);
            if (i >= users.size()) break;
            outputs[i] = buildUser(split, catalog, options, users[i], infoYear);
            std::size_t finished = done.fetch_add(1) + 1;
            if (finished % 250 == 0 || finished == users.size()) {
                std::cerr << "  " << finished << "/" << users.size() << " users, " << number(secondsSince(start))
                          << " s\n";
            }
        }
    };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threadCount; ++t) pool.emplace_back(work);
    for (std::thread& thread : pool) thread.join();

    std::filesystem::path outPath(options.out);
    if (outPath.has_parent_path()) std::filesystem::create_directories(outPath.parent_path());
    std::ofstream table(options.out);
    std::ofstream summary(summaryPath(options.out));
    if (!table || !summary) {
        std::cerr << "Error: cannot write " << options.out << "\n";
        return 1;
    }
    table << header();
    summary << "user,profile_size,history_size,targets,targets_in_candidates,candidates,unseen_movies\n";
    std::size_t totalRows = 0, totalTargets = 0, totalHits = 0;
    for (std::size_t i = 0; i < outputs.size(); ++i) {
        table << outputs[i].rows;
        summary << outputs[i].summary;
        totalRows += outputs[i].rowCount;
        totalTargets += split.targets.at(users[i]).size();
        totalHits += outputs[i].hits;
    }
    std::cerr << "Wrote " << totalRows << " rows to " << options.out << " and " << outputs.size() << " users to "
              << summaryPath(options.out) << "\n";
    std::cerr << "Candidate recall: " << totalHits << "/" << totalTargets << " targets are among the candidates\n";
    std::cerr << "Total time " << number(secondsSince(start)) << " s\n";
    return 0;
}
