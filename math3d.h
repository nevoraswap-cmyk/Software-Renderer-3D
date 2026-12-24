#pragma once
#include <cmath>

struct Vec3 {
    double x, y, z;
    Vec3 operator+(Vec3 other) const { return {x + other.x, y + other.y, z + other.z}; }
    Vec3 operator-(Vec3 other) const { return {x - other.x, y - other.y, z - other.z}; }
    Vec3 operator*(double factor) const { return {x * factor, y * factor, z * factor}; }
};

double dot(Vec3 left, Vec3 right) {
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

Vec3 cross(Vec3 left, Vec3 right) {
    return {left.y * right.z - left.z * right.y,
            left.z * right.x - left.x * right.z,
            left.x * right.y - left.y * right.x};
}

Vec3 normalize(Vec3 vector) {
    double length = std::sqrt(dot(vector, vector));
    return length > 0 ? vector * (1 / length) : Vec3{};
}

struct Vec4 { double x, y, z, w; };
constexpr int dimension = 4;
struct Matrix {
    double cell[dimension][dimension]{};

    static Matrix identity() {
        Matrix result;
        for (int index = 0; index < dimension; ++index) result.cell[index][index] = 1;
        return result;
    }

    Matrix multiply(const Matrix& right) const {
        Matrix result;
        for (int row = 0; row < dimension; ++row)
            for (int column = 0; column < dimension; ++column)
                for (int inner = 0; inner < dimension; ++inner)
                    result.cell[row][column] += cell[row][inner] * right.cell[inner][column];
        return result;
    }

    Vec4 transform(Vec3 vector, double w) const {
        // У точки w = 1, у направления w = 0, поэтому перенос на него не действует.
        double input[] = {vector.x, vector.y, vector.z, w};
        double output[dimension]{};
        for (int row = 0; row < dimension; ++row)
            for (int column = 0; column < dimension; ++column)
                output[row] += cell[row][column] * input[column];
        return {output[0], output[1], output[2], output[3]};
    }
};

Vec3 xyz(Vec4 vector) { return {vector.x, vector.y, vector.z}; }

Matrix rotateX(double angle) {
    Matrix result = Matrix::identity();
    result.cell[1][1] = result.cell[2][2] = std::cos(angle);
    result.cell[1][2] = -std::sin(angle);
    result.cell[2][1] = std::sin(angle);
    return result;
}

Matrix rotateY(double angle) {
    Matrix result = Matrix::identity();
    result.cell[0][0] = result.cell[2][2] = std::cos(angle);
    result.cell[0][2] = std::sin(angle);
    result.cell[2][0] = -std::sin(angle);
    return result;
}

Matrix makeView(Vec3 eye) {
    // Камера на положительной полуоси Z смотрит вдоль -Z, поворот не нужен.
    Matrix view = Matrix::identity();
    view.cell[0][3] = -eye.x;
    view.cell[1][3] = -eye.y;
    view.cell[2][3] = -eye.z;
    return view;
}

Matrix makePerspective(double fovY, double aspect, double nearZ, double farZ) {
    Matrix projection;
    double focal = 1 / std::tan(fovY / 2);
    projection.cell[0][0] = focal / aspect;
    projection.cell[1][1] = focal;
    projection.cell[2][2] = -(farZ + nearZ) / (farZ - nearZ);
    projection.cell[2][3] = -2 * farZ * nearZ / (farZ - nearZ);
    projection.cell[3][2] = -1;  // w = -z камеры, перед ней w положительно.
    return projection;
}
