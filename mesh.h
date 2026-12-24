#pragma once
#include "math3d.h"
#include <vector>

constexpr double pi = 3.141592653589793;
constexpr Vec3 faceColors[] = {{0.10,0.78,0.80}, {0.72,0.49,0.96}, {1,0.51,0.32},
                               {0.26,0.52,0.95}, {1,0.76,0.34}, {0.37,0.83,0.58}};

struct Edge { int start, end; };
struct Triangle { int first, second, third; Vec3 color; };
struct Mesh {
    std::vector<Vec3> vertices;
    std::vector<Edge> edges;
    std::vector<Triangle> triangles;
};

void addQuad(Mesh& mesh, int first, int second, int third, int fourth, Vec3 color) {
    mesh.triangles.push_back({first, second, third, color});
    mesh.triangles.push_back({first, third, fourth, color});
}

Mesh makeCube() {
    Mesh cube;
    cube.vertices = {{-1,-1,1}, {1,-1,1}, {1,1,1}, {-1,1,1},
                     {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,1,-1}};
    // Обход против часовой стрелки при взгляде снаружи даёт внешнюю нормаль.
    addQuad(cube, 0,1,2,3, faceColors[0]);
    addQuad(cube, 5,4,7,6, faceColors[1]);
    addQuad(cube, 1,5,6,2, faceColors[2]);
    addQuad(cube, 4,0,3,7, faceColors[3]);
    addQuad(cube, 3,2,6,7, faceColors[4]);
    addQuad(cube, 4,5,1,0, faceColors[5]);
    // Два квадрата и четыре связи между ними. Диагонали граней не рисуем.
    cube.edges = {{0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4},
                  {0,4},{1,5},{2,6},{3,7}};
    return cube;
}
