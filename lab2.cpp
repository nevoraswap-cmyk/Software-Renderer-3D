#include "line.h"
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

constexpr Vec3 wireColor{0.37,0.94,0.91};
enum class Mode { Wire, Solid };
static_assert(nearZ > 0 && farZ > nearZ && frameCount > 0);

struct Image {
    // Бесконечность пропустит первый фрагмент при любом допустимом z.
    std::vector<Vec3> color = std::vector<Vec3>(width * height, background);
    std::vector<double> depth = std::vector<double>(width * height, std::numeric_limits<double>::infinity());
};

struct Vertex {
    Vec4 clip;
    Vec3 world;
};

std::vector<Vertex> projectMesh(const Mesh& mesh, const Matrix& model) {
    Matrix projection = makePerspective(fovY, double(width) / height, nearZ, farZ);
    // Вектор-столбец справа. Сначала действует модель M, затем вид V и проекция P.
    Matrix mvp = projection.multiply(makeView(camera)).multiply(model);
    std::vector<Vertex> result;
    for (Vec3 position : mesh.vertices)
        result.push_back({mvp.transform(position), xyz(model.transform(position))});
    return result;
}

// В нашей проекции w = -z камеры. Находим точку отрезка, где w равно bound.
Vec4 intersection(Vec4 a, Vec4 b, double bound) {
    double t = (bound - a.w) / (b.w - a.w);
    return {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y),
            a.z + t * (b.z - a.z), bound};
}

bool clipEdge(Vec4& a, Vec4& b) {
    if (a.w >= nearZ && a.w <= farZ && b.w >= nearZ && b.w <= farZ) return true;
    if (a.w > b.w) std::swap(a, b);
    if (b.w < nearZ || a.w > farZ) return false;
    if (a.w < nearZ) a = intersection(a, b, nearZ);
    if (b.w > farZ) b = intersection(a, b, farZ);
    return true;
}

// Обходим замкнутый контур и оставляем часть по нужную сторону плоскости.
std::vector<Vec4> clipPolygon(const std::vector<Vec4>& polygon, double bound, bool keepGreater) {
    std::vector<Vec4> result;
    if (polygon.empty()) return result;
    auto inside = [=](Vec4 v) { return keepGreater ? v.w >= bound : v.w <= bound; };
    Vec4 a = polygon.back();
    for (Vec4 b : polygon) {
        if (inside(a) != inside(b) && a.w != bound && b.w != bound) result.push_back(intersection(a, b, bound));
        if (inside(b)) result.push_back(b);
        a = b;
    }
    return result;
}

Vec3 toScreen(Vec4 clip) {
    if (clip.w < nearZ || clip.w > farZ) throw std::runtime_error("Unclipped vertex");
    Vec3 ndc{clip.x / clip.w, clip.y / clip.w, clip.z / clip.w};
    return {(1 + ndc.x) * 0.5 * (width - 1),
            (1 - ndc.y) * 0.5 * (height - 1), ndc.z};
}

void drawEdge(Image& image, Vec4 a, Vec4 b) {
    if (!clipEdge(a, b)) return;
    Vec3 start = toScreen(a), end = toScreen(b);
    Point first{int(std::round(start.x)), int(std::round(start.y))};
    Point last{int(std::round(end.x)), int(std::round(end.y))};
    for (Point pixel : drawLine(first, last))
        if (pixel.x >= 0 && pixel.x < width && pixel.y >= 0 && pixel.y < height)
            image.color[pixel.y * width + pixel.x] = wireColor;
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

Image renderFrame(const Mesh& cube, double angle, Mode mode) {
    Image image;
    Matrix model = rotateX(tilt).multiply(rotateY(angle));
    auto vertices = projectMesh(cube, model);
    if (mode == Mode::Wire) {
        for (Edge edge : cube.edges)
            drawEdge(image, vertices[edge.start].clip, vertices[edge.end].clip);
        return image;
    }
    for (const Triangle& triangle : cube.triangles) {
        const auto& a = vertices[triangle.first];
        const auto& b = vertices[triangle.second];
        const auto& c = vertices[triangle.third];
        // Для отсечения достаточно знака скалярного произведения.
        Vec3 normal = cross(b.world - a.world, c.world - a.world);
        if (dot(normal, camera - a.world) <= 0) continue;
        auto polygon = clipPolygon({a.clip, b.clip, c.clip}, nearZ, true);
        polygon = clipPolygon(polygon, farZ, false);
        // После обрезки может остаться больше трёх вершин. Собираем веер.
        for (size_t i = 1; i + 1 < polygon.size(); ++i)
            rasterizeTriangle(image, toScreen(polygon[0]), toScreen(polygon[i]),
                              toScreen(polygon[i + 1]), triangle.color);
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

void renderSeries(const Mesh& cube, Mode mode, const std::string& folder) {
    std::filesystem::create_directories(folder);
    double totalMs = 0;
    for (int frame = 0; frame < frameCount; ++frame) {
        auto start = std::chrono::steady_clock::now();
        Image image = renderFrame(cube, frame * angleStep, mode);
        auto elapsed = std::chrono::steady_clock::now() - start;
        totalMs += std::chrono::duration<double, std::milli>(elapsed).count();
        std::ostringstream path;
        path << folder << "/frame_" << std::setfill('0') << std::setw(digits) << frame << ".ppm";
        saveFrame(image, path.str());
    }
    std::cout << folder << "   frames: " << frameCount << (mode == Mode::Wire ? ", edges: " : ", triangles: ")
              << (mode == Mode::Wire ? cube.edges.size() : cube.triangles.size())
              << ", ms/frame excluding file output: " << std::fixed << std::setprecision(2) << totalMs / frameCount << '\n';
}

int main() {
    try {
        Mesh cube = makeCube();
        renderSeries(cube, Mode::Wire, "frames/1_wire");
        renderSeries(cube, Mode::Solid, "frames/2_solid");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
