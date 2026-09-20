# Movie Recommendation Engine

MovieLens verisi üzerinde çalışan, C++ ile yazılmış bir film öneri programı.
Kullanıcılar ve filmler iki parçalı (bipartite) bir graf olarak tutulur ve bir kullanıcıya 5 farklı yöntemle film önerilir.

## Öneri yöntemleri

| # | Yöntem | Nasıl çalışır |
|---|---|---|
| 1 | Rastgele | İzlenmemiş filmlerden rastgele seçer (karşılaştırma için alt sınır) |
| 2 | Derece | İzlenmemiş filmlerden en çok puanlananları önerir (popülerlik) |
| 3 | En benzer kullanıcı | En benzer kullanıcının beğendiği ve senin izlemediğin filmler. Yetmezse sıradaki benzer kullanıcıya geçer |
| 4 | Dijkstra | Graf üzerinde kullanıcı → film → kullanıcı → film yollarıyla en "yakın" filmler. Kenar ağırlığı `1 / puan` |
| 5 | k en yakın komşu | En benzer 30 kullanıcının puanlarından tahmin üretir, en yüksek tahminli filmleri önerir |

Kullanıcı benzerliği, ortak filmler üzerinden hesaplanan **ortalaması çıkarılmış Pearson korelasyonudur**.
Az sayıda ortak filmi olan çiftlerin benzerliği zayıflatılır.
5\. yöntemin tahmin formülü:

```
tahmin(u, film) = ortalama(u) + Σ benzerlik(u,v) · (puan(v,film) − ortalama(v)) / Σ benzerlik(u,v)
```

## Derleme ve çalıştırma

Gerekenler: C++17 destekli bir derleyici (g++ 9+ ya da clang). Windows'ta WSL ya da MinGW kullanılabilir.

```bash
make
./program
```

`make` yoksa:

```bash
g++ -std=c++17 -O2 file.cpp recommendation.cpp main.cpp -o program
```

Program varsayılan olarak `ratings.csv` dosyasını, o yoksa `ratings_sample.csv` dosyasını ve `movies.csv` dosyasını okur.
Başka dosyalar da verilebilir:

```bash
./program data/ml-latest-small/ratings.csv data/ml-latest-small/movies.csv
```

## Testler

```bash
make test
```

Testlerin kapsadığı konular:
- CSV ayrıştırma: tırnak içindeki virgüller, `""` kaçışları, Windows satır sonları
- Dosyaların eksiksiz okunması: 87.585 film, 100.000 puan
- Benzerlik ve Dijkstra'nın özellikleri
- Her yöntemin sadece gerçek ve izlenmemiş filmleri, tekrarsız olarak önermesi

## Veri

Veri [GroupLens MovieLens](https://grouplens.org/datasets/movielens/) setlerinden gelir.
Repodaki `movies.csv` dosyası MovieLens 32M setinin film listesidir. `ratings_sample.csv` ise aynı setten alınmış 626 kullanıcıya ait 100.000 puanlık bir örnektir.

Daha büyük veriyle çalışmak için GroupLens'ten indirebilirsiniz:

| Set | Boyut | Link |
|---|---|---|
| ml-latest-small | 1 MB | https://files.grouplens.org/datasets/movielens/ml-latest-small.zip |
| ml-32m | 239 MB | https://files.grouplens.org/datasets/movielens/ml-32m.zip |

Zip dosyalarını `data/` klasörüne açın. Bu klasör git tarafından yok sayılır.
MovieLens verisi GroupLens'in [kullanım koşullarına](https://files.grouplens.org/datasets/movielens/ml-32m-README.html) tabidir.

## Dosyalar

| Dosya | İçerik |
|---|---|
| `graph.h` | Graf yapısı (`BipartiteGraph`), film kaydı (`Movie`) ve fonksiyon bildirimleri |
| `file.cpp` | CSV okuma: tırnaklı alanlar, sütunların isimle bulunması, bozuk satırların raporlanması |
| `recommendation.cpp` | Benzerlik, Dijkstra ve 5 öneri yöntemi |
| `main.cpp` | Komut satırı arayüzü |
| `tests/test_main.cpp` | Testler |
