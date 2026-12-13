#pragma once
#include <algorithm>
#include <array>
#include <random>

namespace gemfall {
constexpr int width = 7, height = 14;
using Trio = std::array<int, 3>;
using Board = std::array<std::array<int, width>, height>;

struct Game {
    std::minstd_rand rng;
    Board board{};
    Trio piece{}, next{};
    int x{}, y{}, score{}, cleared{}, chain{}, best{};
    double elapsed{};
    bool over{}, paused{};

    explicit Game(unsigned seed) : rng(seed) { restart(); }

    Trio roll() {
        std::uniform_int_distribution<int> kind(1, 5);
        return {kind(rng), kind(rng), kind(rng)};
    }
    void restart() {
        board = {};
        score = cleared = chain = 0;
        paused = false;
        next = roll();
        spawn();
    }
    bool fits(int col, int row) const {
        if (col < 0 || col >= width || row < 0 || row > height - 3) return false;
        return !board[row][col] && !board[row + 1][col] && !board[row + 2][col];
    }
    void spawn() {
        x = width / 2;
        y = 0;
        piece = next;
        next = roll();
        elapsed = 0;
        over = !fits(x, y);
    }
    int level() const { return 1 + cleared / 30; }
    double interval() const { return std::max(0.12, 0.82 - 0.055 * (level() - 1)); }
    bool playing() const { return !over && !paused; }
    void move(int dx) {
        if (playing() && fits(x + dx, y)) x += dx;
    }
    void cycle() {
        if (playing()) std::rotate(piece.begin(), piece.begin() + 1, piece.end());
    }
    int landing() const {
        int row = y;
        while (fits(x, row + 1))
            ++row;
        return row;
    }
    int clear_wave() {
        // Mark every matching triple before gravity so intersections score once.
        Board marked{};
        for (int r = 0; r < height; ++r)
            for (int c = 0; c < width; ++c) {
                const int gem = board[r][c];
                if (!gem) continue;
                for (auto [dx, dy] : {std::pair{1, 0}, {0, 1}, {1, 1}, {-1, 1}}) {
                    const int end = c + 2 * dx;
                    if (end < 0 || end >= width || r + 2 * dy >= height) continue;
                    if (board[r + dy][c + dx] == gem && board[r + 2 * dy][end] == gem)
                        marked[r][c] = marked[r + dy][c + dx] = marked[r + 2 * dy][end] = 1;
                }
            }
        int count = 0;
        for (int c = 0; c < width; ++c) {
            int dest = height;
            for (int r = height - 1; r >= 0; --r) {
                if (marked[r][c])
                    ++count;
                else if (board[r][c])
                    board[--dest][c] = board[r][c];
            }
            while (dest)
                board[--dest][c] = 0;
        }
        return count;
    }
    void lock() {
        for (int i = 0; i < 3; ++i)
            board[y + i][x] = piece[i];
        chain = 0;
        while (int count = clear_wave()) {
            score += 10 * count * (++chain);
            cleared += count;
        }
        best = std::max(best, score);
        spawn();
    }
    void drop() {
        if (!playing()) return;
        y = landing();
        lock();
    }
    void tick(double seconds) {
        if (!playing()) return;
        elapsed += seconds;
        while (elapsed >= interval()) {
            elapsed -= interval();
            if (!fits(x, y + 1)) {
                lock();
                break;
            }
            ++y;
        }
    }
};
} // namespace gemfall
