#include "line.h"
#include "mesh.h"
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
constexpr double torusScale = 0.63, half = 0.5;
constexpr Vec3 camera{0,0,5}, light{5,5,5};
constexpr Vec3 background{0.035,0.067,0.13}, wireColor{0.37,0.94,0.91};
constexpr Vec3 cubeColor{0.21,0.65,0.98}, white{1,1,1};
constexpr double ambient = 0.19, diffuse = 0.88, specular = 0.75, shininess = 36;
enum class Mode { Wire, Solid, Gouraud, Phong };

struct Image {
    // Бесконечность пропустит первый фрагмент при любом допустимом z.
    std::vector<Vec3> color = std::vector<Vec3>(width * height, background);
    std::vector<double> depth = std::vector<double>(width * height, std::numeric_limits<double>::infinity());
};

struct ScreenVertex {
    Vec3 screen, world, normal, color;
    double inverseW = 0;
};

Matrix makeModel(double angle, double scale) {
    Matrix size = Matrix::identity();
    size.cell[0][0] = size.cell[1][1] = size.cell[2][2] = scale;
    return rotateX(tilt).multiply(rotateY(angle)).multiply(size);
}

std::vector<ScreenVertex> projectMesh(const Mesh& mesh, const Matrix& model, Vec3 eye) {
    Matrix projection = makePerspective(fovY, double(width) / height, nearZ, farZ);
    // Вектор-столбец умножаем справа, поэтому первой действует модель.
    Matrix mvp = projection.multiply(makeView(eye)).multiply(model);
    std::vector<ScreenVertex> result;
    for (Vertex vertex : mesh.vertices) {
        Vec4 clip = mvp.transform(vertex.position, 1);
        ScreenVertex output{};
        // Сохраняем индекс даже для отброшенной вершины. Нулевой inverseW служит меткой.
        if (clip.w >= nearZ && clip.w <= farZ) {
            output.inverseW = 1 / clip.w;
            Vec3 ndc = xyz(clip) * output.inverseW;
            output.screen = {(1 + ndc.x) * half * (width - 1),
                             (1 - ndc.y) * half * (height - 1), ndc.z};
            output.world = xyz(model.transform(vertex.position, 1));
            // Допустимо при поворотах и равномерном положительном масштабе.
            output.normal = normalize(xyz(model.transform(vertex.normal, 0)));
        }
        result.push_back(output);
    }
    return result;
}

void drawEdges(Image& image, const Mesh& mesh, const std::vector<ScreenVertex>& vertices) {
    for (Edge edge : mesh.edges) {
        const auto& start = vertices[edge.start];
        const auto& end = vertices[edge.end];
        if (!start.inverseW || !end.inverseW) continue;
        Point first{int(std::round(start.screen.x)), int(std::round(start.screen.y))};
        Point last{int(std::round(end.screen.x)), int(std::round(end.screen.y))};
        for (Point pixel : drawLine(first, last))
            if (pixel.x >= 0 && pixel.x < width && pixel.y >= 0 && pixel.y < height)
                image.color[pixel.y * width + pixel.x] = wireColor;
    }
}

Vec3 applyLighting(Vec3 position, Vec3 normal, Vec3 base) {
    Vec3 toLight = normalize(light - position);
    Vec3 toEye = normalize(camera - position);
    double cosine = std::max(0.0, dot(normal, toLight));
    Vec3 reflected = normal * (2 * cosine) - toLight;
    // На неосвещённой стороне отражённого блика быть не должно.
    double highlight = cosine > 0 ? std::pow(std::max(0.0, dot(reflected, toEye)), shininess) : 0;
    return base * (ambient + diffuse * cosine) + white * (specular * highlight);
}

double signedArea(Vec3 first, Vec3 second, Vec3 point) {
    return (second.x - first.x) * (point.y - first.y)
         - (second.y - first.y) * (point.x - first.x);
}

void rasterizeTriangle(Image& image, ScreenVertex first, ScreenVertex second,
                       ScreenVertex third, Vec3 base, Mode mode) {
    Vec3 a = first.screen, b = second.screen, c = third.screen;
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
            if (mode == Mode::Solid) {
                image.color[index] = base;
                continue;
            }
            // Для атрибутов в мире нужна поправка на перспективу.
            alpha *= first.inverseW;
            beta *= second.inverseW;
            gamma *= third.inverseW;
            double sum = alpha + beta + gamma;
            auto interpolate = [=](Vec3 start, Vec3 middle, Vec3 end) {
                return (start * alpha + middle * beta + end * gamma) * (1 / sum);
            };
            if (mode == Mode::Gouraud) {
                image.color[index] = interpolate(first.color, second.color, third.color);
            } else {
                Vec3 position = interpolate(first.world, second.world, third.world);
                Vec3 normal = normalize(interpolate(first.normal, second.normal, third.normal));
                image.color[index] = applyLighting(position, normal, base);
            }
        }
    }
}

Image renderFrame(const Mesh& mesh, double angle, Mode mode, bool isTorus) {
    Image image;
    Matrix model = makeModel(angle, isTorus ? torusScale : 1);
    auto vertices = projectMesh(mesh, model, camera);
    if (mode == Mode::Wire) {
        drawEdges(image, mesh, vertices);
        return image;
    }
    for (Triangle triangle : mesh.triangles) {
        ScreenVertex first = vertices[triangle.first], second = vertices[triangle.second];
        ScreenVertex third = vertices[triangle.third];
        // Простое отсечение целого примитива. Наши модели полностью между near и far.
        if (!first.inverseW || !second.inverseW || !third.inverseW) continue;
        Vec3 face = normalize(cross(second.world - first.world, third.world - first.world));
        if (dot(face, camera - first.world) <= 0) continue;
        // Копии позволяют задать разные нормали у общей вершины куба без изменения меша.
        if (!isTorus) first.normal = second.normal = third.normal = face;
        Vec3 base = mode == Mode::Solid || isTorus ? triangle.color : cubeColor;
        if (mode == Mode::Gouraud) {
            first.color = applyLighting(first.world, first.normal, base);
            second.color = applyLighting(second.world, second.normal, base);
            third.color = applyLighting(third.world, third.normal, base);
        }
        rasterizeTriangle(image, first, second, third, base, mode);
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

void renderSeries(const Mesh& mesh, Mode mode, bool isTorus, const std::string& folder, int count) {
    std::filesystem::create_directories(folder);
    double totalMs = 0;
    for (int frame = 0; frame < count; ++frame) {
        auto start = std::chrono::steady_clock::now();
        Image image = renderFrame(mesh, frame * angleStep, mode, isTorus);
        auto elapsed = std::chrono::steady_clock::now() - start;
        totalMs += std::chrono::duration<double, std::milli>(elapsed).count();
        std::ostringstream path;
        path << folder << "/frame_" << std::setfill('0') << std::setw(digits) << frame << ".ppm";
        saveFrame(image, path.str());
    }
    std::cout << folder << "   frames: " << count << ", triangles: " << mesh.triangles.size()
              << ", ms/frame excluding file output: " << std::fixed << std::setprecision(2) << totalMs / count << '\n';
}

int main() {
    try {
        Mesh cube = makeCube();
        renderSeries(cube, Mode::Wire, false, "frames/1_wire", frameCount);
        renderSeries(cube, Mode::Solid, false, "frames/2_solid", frameCount);
        renderSeries(cube, Mode::Phong, false, "frames/3_phong", frameCount);
        renderSeries(makeTorus(fineU, fineV), Mode::Phong, true, "frames/4_torus", frameCount);
        renderSeries(cube, Mode::Gouraud, false, "frames/compare_gouraud", 1);
        renderSeries(makeTorus(coarseU, coarseV), Mode::Phong, true, "frames/compare_coarse", 1);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
