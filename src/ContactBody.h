#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

namespace Promzona
{
    constexpr double pi = std::numbers::pi;

    template <class T> constexpr T clamp(T x, T lo, T hi)
    {
        return std::clamp(x, lo, hi);
    }

    inline double smooth(double t)
    {
        t = clamp(t, 0., 1.);
        return t * t * (3 - 2 * t);
    }

    inline double wrap(double a)
    {
        return std::remainder(a, 2 * pi);
    }

    struct Vec2
    {
        double x{}, z{};
        Vec2 operator+(Vec2 b) const { return {x + b.x, z + b.z}; }
        Vec2 operator-(Vec2 b) const { return {x - b.x, z - b.z}; }
        Vec2 operator-() const { return {-x, -z}; }
        Vec2 operator*(double s) const { return {x * s, z * s}; }
        Vec2 operator/(double s) const { return {x / s, z / s}; }

        Vec2 &operator+=(Vec2 b)
        {
            x += b.x;
            z += b.z;
            return *this;
        }

        Vec2 &operator-=(Vec2 b)
        {
            x -= b.x;
            z -= b.z;
            return *this;
        }

        Vec2 &operator*=(double s)
        {
            x *= s;
            z *= s;
            return *this;
        }

        double length2() const { return x * x + z * z; }
        double length() const { return std::sqrt(length2()); }
        Vec2 unit() const { return *this / std::max(1e-12, length()); }
    };

    inline double dot(Vec2 a, Vec2 b)
    {
        return a.x * b.x + a.z * b.z;
    }

    inline double cross(Vec2 a, Vec2 b)
    {
        return a.x * b.z - a.z * b.x;
    }

    inline Vec2 perpendicular(Vec2 a)
    {
        return {-a.z, a.x};
    }

    inline Vec2 rotate(Vec2 a, double r)
    {
        return {a.x * std::cos(r) - a.z * std::sin(r), a.x * std::sin(r) + a.z * std::cos(r)};
    }

    struct Body
    {
        Vec2 p{}, v{};
        double angle{}, w{}, invMass{}, invI{}, halfW{.9}, halfH{2.1}, radius{.32};
        double friction{.45}, restitution{.15}, height{}, verticalExtent{1.6};
        int roadLevel{};
        double verticalSpeed{};
        bool circle{}, sleeping{};
        double sleepTimer{};
        std::uint32_t id{};

        bool is_static() const
        {
            return invMass == 0;
        }

        void wake()
        {
            sleeping = false;
            sleepTimer = 0;
        }

        Vec2 velocity_at(const Vec2& point) const
        {
            return v + perpendicular(point - p) * w;
        }

        void impulse(const Vec2& impulse, const Vec2& offset = {})
        {
            wake();
            v += impulse * invMass;
            w += cross(offset, impulse) * invI;
        }

        void mass(const double kilograms)
        {
            invMass = kilograms > 0 ? 1 / kilograms : 0;
            invI = kilograms > 0 ? 3 / (kilograms * (halfW * halfW + halfH * halfH)) : 0;
        }
    };

}
