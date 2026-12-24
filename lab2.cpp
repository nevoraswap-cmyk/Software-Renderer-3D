#include "mesh.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

constexpr int width = 420, height = 420, frameCount = 72;
constexpr int digits = 4, channelMax = 255;
constexpr double angleStep = 2 * pi / frameCount, tilt = pi / 8;
constexpr double fovY = 46 * pi / 180, nearZ = 0.1, farZ = 30;
constexpr Vec3 camera{0,0,5};
constexpr Vec3 background{0.035,0.067,0.13};

struct Image {
    // Бесконечность пропустит первый фрагмент при любом допустимом z.
    std::vector<Vec3> color = std::vector<Vec3>(width * height, background);
    std::vector<double> depth = std::vector<double>(width * height, std::numeric_limits<double>::infinity());
};

struct ScreenVertex {
    Vec3 screen, world;
};

std::vector<ScreenVertex> projectMesh(const Mesh& mesh, const Matrix& model) {
    Matrix projection = makePerspective(fovY, double(width) / height, nearZ, farZ);
    Matrix mvp = projection.multiply(makeView(camera)).multiply(model);
    std::vector<ScreenVertex> result;
    for (Vec3 position : mesh.vertices) {
        Vec4 clip = mvp.transform(position);
        // Куб целиком между near и far при любом угле поворота.
        Vec3 ndc{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
        Vec3 screen{(1 + ndc.x) * 0.5 * (width - 1),
                    (1 - ndc.y) * 0.5 * (height - 1), ndc.z};
        result.push_back({screen, xyz(model.transform(position))});
    }
    return result;
}

double signedArea(Vec3 first, Vec3 second, Vec3 point) {
    return (second.x - first.x) * (point.y - first.y)
         - (second.y - first.y) * (point.x - first.x);
}

void rasterizeTriangle(Image& image, Vec3 a, Vec3 b, Vec3 c, Vec3 color) {
    double area = signedArea(a, b, c);
    if (area == 0) return;  // Проекция выродилась в линию или точку.
    int left = std::max(0, int(std::ceil(std::min({a.x, b.x, c.x}))));
    int right = std::min(width - 1, int(std::floor(std::max({a.x, b.x, c.x}))));
    int top = std::max(0, int(std::ceil(std::min({a.y, b.y, c.y}))));
    int bottom = std::min(height - 1, int(std::floor(std::max({a.y, b.y, c.y}))));
    for (int row = top; row <= bottom; ++row) {
        for (int column = left; column <= right; ++column) {
            Vec3 pixel{double(column), double(row), 0};
            double alpha = signedArea(b, c, pixel) / area;
            double beta = signedArea(c, a, pixel) / area;
            double gamma = signedArea(a, b, pixel) / area;
            if (alpha < 0 || beta < 0 || gamma < 0) continue;
            // z уже поделён на w и меняется линейно в экранных координатах.
            double depth = alpha * a.z + beta * b.z + gamma * c.z;
            int index = row * width + column;
            if (depth >= image.depth[index]) continue;
            image.depth[index] = depth;
            image.color[index] = color;
        }
    }
}

Image renderFrame(const Mesh& cube, double angle) {
    Image image;
    Matrix model = rotateX(tilt).multiply(rotateY(angle));
    auto vertices = projectMesh(cube, model);
    for (const Triangle& triangle : cube.triangles) {
        const auto& a = vertices[triangle.first];
        const auto& b = vertices[triangle.second];
        const auto& c = vertices[triangle.third];
        // Для отсечения достаточно знака скалярного произведения.
        Vec3 normal = cross(b.world - a.world, c.world - a.world);
        if (dot(normal, camera - a.world) <= 0) continue;
        rasterizeTriangle(image, a.screen, b.screen, c.screen, triangle.color);
    }
    return image;
}

void saveFrame(const Image& image, const std::string& path) {
    std::ofstream file(path, std::ios::binary);
    file << "P6\n" << width << ' ' << height << '\n' << channelMax << '\n';
    for (Vec3 pixel : image.color)
        for (double channel : {pixel.x, pixel.y, pixel.z}) {
            auto byte = static_cast<unsigned char>(std::round(std::clamp(channel, 0.0, 1.0) * channelMax));
            file.write(reinterpret_cast<const char*>(&byte), sizeof(byte));
        }
    file.close();
    if (!file) throw std::runtime_error("Could not save " + path);
}

void renderSeries(const Mesh& cube) {
    const std::string folder = "frames/2_solid";
    std::filesystem::create_directories(folder);
    double totalMs = 0;
    for (int frame = 0; frame < frameCount; ++frame) {
        auto start = std::chrono::steady_clock::now();
        Image image = renderFrame(cube, frame * angleStep);
        auto elapsed = std::chrono::steady_clock::now() - start;
        totalMs += std::chrono::duration<double, std::milli>(elapsed).count();
        std::ostringstream path;
        path << folder << "/frame_" << std::setfill('0') << std::setw(digits) << frame << ".ppm";
        saveFrame(image, path.str());
    }
    std::cout << folder << "   frames: " << frameCount << ", triangles: " << cube.triangles.size()
              << ", ms/frame excluding file output: " << std::fixed << std::setprecision(2) << totalMs / frameCount << '\n';
}

int main() {
    try {
        renderSeries(makeCube());
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
