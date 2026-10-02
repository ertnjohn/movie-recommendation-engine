from pathlib import Path

import numpy as np
import pandas as pd

ALGORITHMS = {
    "Popularity": "pop_rank",
    "Most similar user": "sim_rank",
    "kNN prediction": "knn_rank",
    "kNN ranking": "knnr_rank",
    "RP3beta": "rp3_rank",
}
RANK_COLUMNS = list(ALGORITHMS.values())
SCORE_COLUMNS = ["knn_score", "knnr_score", "rp3_score"]
FEATURES = [
    "user_count", "user_mean",
    "pop_rank", "sim_rank", "knn_score", "knn_rank", "knnr_score", "knnr_rank", "rp3_score", "rp3_rank",
    "movie_count", "movie_mean", "movie_recent", "movie_age", "genre_match",
]
LABEL = "label"
K = 10


def users_path(table_path):
    path = Path(table_path)
    return path.with_name(path.stem + "_users.csv")


def load_table(table_path):
    table = pd.read_csv(table_path)
    table = table.sort_values(["user", "movie"], kind="stable").reset_index(drop=True)
    users = pd.read_csv(users_path(table_path)).set_index("user")
    return table, users


def split_users(users, valid_share, seed):
    ids = np.array(sorted(users))
    rng = np.random.default_rng(seed)
    rng.shuffle(ids)
    cut = int(round(len(ids) * (1 - valid_share)))
    return set(ids[:cut].tolist()), set(ids[cut:].tolist())


def group_sizes(table):
    return table.groupby("user", sort=False).size().to_numpy()


def add_algorithm_orders(table, top):
    for column in RANK_COLUMNS:
        table["order_" + column] = -table[column].fillna(top + 1)
    return table


def rank_metrics(table, score_column, users, k=K):
    ranked = table[["user", LABEL, score_column]].sort_values(
        ["user", score_column], ascending=[True, False], kind="stable")
    ranked["position"] = ranked.groupby("user").cumcount()
    top = ranked[ranked["position"] < k]
    discounts = 1.0 / np.log2(np.arange(2, k + 2))
    gains = top[LABEL].to_numpy() * discounts[top["position"].to_numpy()]
    dcg = pd.Series(gains, index=top["user"].to_numpy()).groupby(level=0).sum()
    hits = top.groupby("user")[LABEL].sum()

    ids = users.index
    targets = users["targets"].reindex(ids).to_numpy()
    ideal = np.array([discounts[:min(k, t)].sum() for t in targets])
    dcg = dcg.reindex(ids, fill_value=0.0).to_numpy()
    hits = hits.reindex(ids, fill_value=0).to_numpy()
    return pd.DataFrame({
        "ndcg": dcg / ideal,
        "hit": (hits > 0).astype(float),
        "precision": hits / k,
        "recall": hits / targets,
    }, index=ids)
