import argparse
import json
from pathlib import Path

import joblib
import lightgbm as lgb
import numpy as np
import pandas as pd
from sklearn.linear_model import LogisticRegression
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

from common import ALGORITHMS, FEATURES, LABEL, RANK_COLUMNS, SCORE_COLUMNS, add_algorithm_orders, group_sizes, \
    load_table, rank_metrics, split_users


def linear_features(frame, top, medians):
    out = pd.DataFrame(index=frame.index)
    for column in RANK_COLUMNS:
        out[column + "_present"] = frame[column].notna().astype(float)
        out[column] = frame[column].fillna(top + 1)
    for column in SCORE_COLUMNS:
        out[column] = frame[column].fillna(0.0)
    out["user_count"] = frame["user_count"]
    out["user_mean"] = frame["user_mean"]
    out["movie_count"] = np.log1p(frame["movie_count"])
    out["movie_recent"] = np.log1p(frame["movie_recent"])
    out["movie_mean"] = frame["movie_mean"]
    out["movie_age"] = frame["movie_age"].fillna(medians["movie_age"])
    out["genre_known"] = frame["genre_match"].notna().astype(float)
    out["genre_match"] = frame["genre_match"].fillna(0.0)
    return out


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--train", default="results/train_2018.csv")
    parser.add_argument("--models", default="models")
    parser.add_argument("--valid-share", type=float, default=0.2)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--top", type=int, default=50)
    args = parser.parse_args()

    table, users = load_table(args.train)
    train_ids, valid_ids = split_users(users.index, args.valid_share, args.seed)
    train = table[table["user"].isin(train_ids)].reset_index(drop=True)
    valid = table[table["user"].isin(valid_ids)].reset_index(drop=True)
    print(f"train: {len(train_ids)} users, {len(train)} rows, {train[LABEL].mean():.4f} positive")
    print(f"valid: {len(valid_ids)} users, {len(valid)} rows, {valid[LABEL].mean():.4f} positive")

    medians = {"movie_age": float(train["movie_age"].median())}
    logreg = make_pipeline(StandardScaler(), LogisticRegression(max_iter=2000))
    logreg.fit(linear_features(train, args.top, medians), train[LABEL])
    valid["score_logreg"] = logreg.predict_proba(linear_features(valid, args.top, medians))[:, 1]

    ranker = lgb.LGBMRanker(
        objective="lambdarank",
        n_estimators=3000,
        learning_rate=0.05,
        num_leaves=63,
        min_child_samples=200,
        subsample=0.8,
        subsample_freq=1,
        colsample_bytree=0.8,
        random_state=args.seed,
        verbose=-1,
    )
    ranker.fit(
        train[FEATURES], train[LABEL], group=group_sizes(train),
        eval_X=(valid[FEATURES],), eval_y=(valid[LABEL],), eval_group=[group_sizes(valid)], eval_at=[10],
        callbacks=[lgb.early_stopping(100, verbose=False), lgb.log_evaluation(100)],
    )
    print(f"LightGBM stopped at {ranker.best_iteration_} trees")
    valid["score_lgbm"] = ranker.predict(valid[FEATURES], num_iteration=ranker.best_iteration_)

    valid = add_algorithm_orders(valid, args.top)
    valid_users = users.loc[sorted(valid_ids)]
    rows = []
    for name, column in ALGORITHMS.items():
        rows.append((name, rank_metrics(valid, "order_" + column, valid_users).mean()))
    rows.append(("Logistic regression", rank_metrics(valid, "score_logreg", valid_users).mean()))
    rows.append(("LightGBM LambdaRank", rank_metrics(valid, "score_lgbm", valid_users).mean()))
    report = pd.DataFrame({name: values for name, values in rows}).T
    print("\nValidation users (20% of 2018-2019), not the final test:")
    print(report.round(4).to_string())

    importance = pd.Series(ranker.booster_.feature_importance("gain"), index=FEATURES)
    importance = (importance / importance.sum()).sort_values(ascending=False)
    print("\nLightGBM feature importance (share of gain):")
    print(importance.round(3).to_string())

    out = Path(args.models)
    out.mkdir(parents=True, exist_ok=True)
    ranker.booster_.save_model(str(out / "lgbm_ranker.txt"), num_iteration=ranker.best_iteration_)
    joblib.dump({"model": logreg, "medians": medians, "top": args.top}, out / "logreg.joblib")
    meta = {
        "train_table": args.train,
        "seed": args.seed,
        "valid_share": args.valid_share,
        "features": FEATURES,
        "best_iteration": int(ranker.best_iteration_),
        "validation": report.round(6).to_dict(orient="index"),
        "importance": importance.round(6).to_dict(),
    }
    (out / "meta.json").write_text(json.dumps(meta, indent=2))
    print(f"\nSaved models to {out}/")


if __name__ == "__main__":
    main()
