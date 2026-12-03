#include "Leaderboard.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <utility>

/**
 * @brief Constructor for RankingResult with top players, cutoffs, and elapsed time.
 *
 * @param top Vector of top-ranked Player objects, in sorted order.
 * @param cutoffs Map of player count thresholds to minimum level cutoffs.
 *   NOTE: This is only ever non-empty for Online::rankIncoming().
 *         This parameter & the corresponding member should be empty
 *         for all Offline algorithms.
 * @param elapsed Time taken to calculate the ranking, in seconds.
 */
RankingResult::RankingResult(const std::vector<Player>& top, const std::unordered_map<size_t, size_t>& cutoffs, double elapsed)
    : top_ { top }
    , cutoffs_ { cutoffs }
    , elapsed_ { elapsed }
{
}

namespace Offline {

int partitionPlayers(std::vector<Player>& players, int low, int high)
{
    int middle = low + (high - low) / 2;

    if (players[middle] < players[low]) {
        std::swap(players[middle], players[low]);
    }
    if (players[high] < players[low]) {
        std::swap(players[high], players[low]);
    }
    if (players[high] < players[middle]) {
        std::swap(players[high], players[middle]);
    }

    std::swap(players[middle], players[high]);
    size_t pivotLevel = players[high].level_;

    int i = low;
    int j = high - 1;

    while (true) {
        while (players[i].level_ < pivotLevel) {
            i++;
        }
        while (j > low && players[j].level_ > pivotLevel) {
            j--;
        }
        if (i >= j) {
            break;
        }
        std::swap(players[i], players[j]);
        i++;
        j--;
    }

    std::swap(players[i], players[high]);
    return i;
}

void quickSelectSort(std::vector<Player>& players, int low, int high, int topStart)
{
    if (low >= high) {
        return;
    }

    int pivotIndex = partitionPlayers(players, low, high);

    if (pivotIndex > topStart) {
        quickSelectSort(players, low, pivotIndex - 1, topStart);
    }

    quickSelectSort(players, pivotIndex + 1, high, topStart);
}

RankingResult quickSelectRank(std::vector<Player>& players)
{
    auto startTime = std::chrono::high_resolution_clock::now();

    int size = players.size();
    int topCount = std::floor(0.1 * players.size());
    int topStart = size - topCount;

    if (topCount > 0) {
        quickSelectSort(players, 0, size - 1, topStart);
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    double elapsed = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    std::vector<Player> top(players.begin() + topStart, players.end());

    return RankingResult(top, {}, elapsed);
}

RankingResult heapRank(std::vector<Player>& players)
{
    auto startTime = std::chrono::high_resolution_clock::now();

    int topCount = std::floor(0.1 * players.size());

    std::make_heap(players.begin(), players.end());

    auto heapEnd = players.end();
    for (int i = 0; i < topCount; i++) {
        std::pop_heap(players.begin(), heapEnd);
        heapEnd--;
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    double elapsed = std::chrono::duration<double, std::milli>(endTime - startTime).count();

    std::vector<Player> top(players.end() - topCount, players.end());

    return RankingResult(top, {}, elapsed);
}

}

namespace Online {

void replaceMin(PlayerIt first, PlayerIt last, Player& target)
{
    int size = std::distance(first, last);

    if (size == 0) {
        return;
    }

    int hole = 0;

    while (2 * hole + 1 < size) {
        int child = 2 * hole + 1;
        int rightChild = child + 1;

        if (rightChild < size && *(first + rightChild) < *(first + child)) {
            child = rightChild;
        }

        if (*(first + child) < target) {
            *(first + hole) = std::move(*(first + child));
            hole = child;
        } else {
            break;
        }
    }

    *(first + hole) = std::move(target);
}

RankingResult rankIncoming(PlayerStream& stream, const size_t& reporting_interval)
{
    std::vector<Player> leaderboard;
    std::unordered_map<size_t, size_t> cutoffs;
    double elapsed = 0;
    size_t count = 0;

    if (reporting_interval == 0) {
        while (stream.remaining() > 0) {
            stream.nextPlayer();
        }
        return RankingResult();
    }

    while (stream.remaining() > 0) {
        Player player = stream.nextPlayer();

        auto startTime = std::chrono::high_resolution_clock::now();

        count++;

        if (leaderboard.size() < reporting_interval) {
            leaderboard.push_back(std::move(player));
            std::push_heap(leaderboard.begin(), leaderboard.end(), std::greater<Player>());
        } else if (player > leaderboard.front()) {
            replaceMin(leaderboard.begin(), leaderboard.end(), player);
        }

        if (count % reporting_interval == 0) {
            cutoffs[count] = leaderboard.front().level_;
        }

        auto endTime = std::chrono::high_resolution_clock::now();
        elapsed += std::chrono::duration<double, std::milli>(endTime - startTime).count();
    }

    auto startTime = std::chrono::high_resolution_clock::now();

    if (count > 0) {
        cutoffs[count] = leaderboard.front().level_;
    }

    std::sort(leaderboard.begin(), leaderboard.end());

    auto endTime = std::chrono::high_resolution_clock::now();
    elapsed += std::chrono::duration<double, std::milli>(endTime - startTime).count();

    return RankingResult(leaderboard, cutoffs, elapsed);
}

}
