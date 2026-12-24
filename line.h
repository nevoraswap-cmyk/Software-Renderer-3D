#pragma once
#include <algorithm>
#include <cstdlib>
#include <vector>

struct Point { int x, y; };

inline std::vector<Point> drawLine(Point start, Point finish) {
    // Перестановка осей сводит крутой склон к пологому.
    const bool steep = std::abs(finish.y - start.y) > std::abs(finish.x - start.x);
    if (steep) {
        std::swap(start.x, start.y);
        std::swap(finish.x, finish.y);
    }
    const int major = std::abs(finish.x - start.x);
    const int minor = std::abs(finish.y - start.y);
    const int stepX = finish.x >= start.x ? 1 : -1;
    const int stepY = finish.y >= start.y ? 1 : -1;
    int decision = 2 * minor - major;
    std::vector<Point> pixels;
    while (true) {
        pixels.push_back(steep ? Point{start.y, start.x} : start);
        if (start.x == finish.x) break;  // Включаем конец, даже если длина нулевая.
        start.x += stepX;
        if (decision >= 0) {             // На середине выбираем диагональный шаг.
            start.y += stepY;
            decision -= 2 * major;
        }
        decision += 2 * minor;
    }
    return pixels;
}
