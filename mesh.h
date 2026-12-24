#pragma once
#include "math3d.h"
#include <vector>

constexpr double pi = 3.141592653589793;
constexpr double majorRadius = 2, tubeRadius = 0.7;
constexpr int fineU = 64, fineV = 32, coarseU = 12, coarseV = 6;
constexpr Vec3 faceColors[] = {{0.10,0.78,0.80}, {0.72,0.49,0.96}, {1,0.51,0.32},
                               {0.26,0.52,0.95}, {1,0.76,0.34}, {0.37,0.83,0.58}};
constexpr Vec3 torusColor{0.12,0.73,0.92};

struct Vertex { Vec3 position, normal; };
struct Triangle { int first, second, third; Vec3 color; };
struct Edge { int start, end; };
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    std::vector<Edge> edges;
};

void addQuad(Mesh& mesh, int first, int second, int third, int fourth, Vec3 color) {
    mesh.triangles.push_back({first, second, third, color});
    mesh.triangles.push_back({first, third, fourth, color});
}

Mesh makeCube() {
    Mesh cube;
    // Углы общие. Жёсткая нормаль выбирается отдельно для каждой грани при рендере.
    for (Vec3 position : std::vector<Vec3>{{-1,-1,1}, {1,-1,1}, {1,1,1}, {-1,1,1},
                                           {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,1,-1}})
        cube.vertices.push_back({position, {}});
    // Обход против часовой стрелки при взгляде снаружи даёт внешнюю нормаль.
    addQuad(cube, 0,1,2,3, faceColors[0]);
    addQuad(cube, 5,4,7,6, faceColors[1]);
    addQuad(cube, 1,5,6,2, faceColors[2]);
    addQuad(cube, 4,0,3,7, faceColors[3]);
    addQuad(cube, 3,2,6,7, faceColors[4]);
    addQuad(cube, 4,5,1,0, faceColors[5]);
    // Диагонали триангуляции в каркасе не нужны.
    cube.edges = {{0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4},
                  {0,4},{1,5},{2,6},{3,7}};
    return cube;
}

Mesh makeTorus(int rings, int sides) {
    Mesh torus;
    for (int ring = 0; ring < rings; ++ring) {
        double u = 2 * pi * ring / rings;
        for (int side = 0; side < sides; ++side) {
            double v = 2 * pi * side / sides;
            double radius = majorRadius + tubeRadius * std::cos(v);
            Vec3 position{radius * std::cos(u), radius * std::sin(u), tubeRadius * std::sin(v)};
            Vec3 normal{std::cos(u) * std::cos(v), std::sin(u) * std::cos(v), std::sin(v)};
            torus.vertices.push_back({position, normal});
            // Обе координаты периодичны. Последний ряд соединяем с первым без дубликатов.
            int nextRing = (ring + 1) % rings, nextSide = (side + 1) % sides;
            addQuad(torus, ring * sides + side, nextRing * sides + side,
                    nextRing * sides + nextSide, ring * sides + nextSide, torusColor);
        }
    }
    return torus;
}
