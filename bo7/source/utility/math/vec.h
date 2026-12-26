#pragma once
#include <cmath>

struct Vector2
{
    float x = {}, y = {};

    inline Vector2 operator-(const Vector2& other) const
    {
        return Vector2{ x - other.x, y - other.y };
    }

    inline Vector2 operator+(const Vector2& other) const
    {
        return Vector2{ x + other.x, y + other.y };
    }

    inline Vector2 operator*(float factor) const
    {
        return Vector2{ x * factor, y * factor };
    }
};

struct Vector3
{
    float x = {}, y = {}, z = {};

    Vector3() : x(0), y(0), z(0) {}
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}

    inline Vector3 operator-(const Vector3& other) const
    {
        return Vector3{ x - other.x, y - other.y, z - other.z };
    }

    inline Vector3 operator+(const Vector3& other) const
    {
        return Vector3{ x + other.x, y + other.y, z + other.z };
    }

    inline Vector3 operator*(float factor) const
    {
        return Vector3{ x * factor, y * factor, z * factor };
    }

    inline float Dot(const Vector3& v) const
    {
        return (x * v.x + y * v.y + z * v.z);
    }

    inline float length() const
    {
        return sqrt(x * x + y * y + z * z);
    }

    inline float distance_to(const Vector3& other) const
    {
        Vector3 delta = *this - other;
        return delta.length();
    }

    inline bool is_zero() const
    {
        return x == 0.0f && y == 0.0f && z == 0.0f;
    }
};

struct Vector4
{
    float x = {}, y = {}; float z = {}, w = {};
};