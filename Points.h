/*
 * Points.h
 *
 *  Created on: Sep 28, 2022
 *      Author: sergey
 */

#ifndef POINTS_H_
#define POINTS_H_

#include <stddef.h>
#include <vector>
#include <array>

#include "Eigen/Eigen"
#include "span.h"

namespace Skasp {

//////////////////////////////////////////////////////////////////////////
///                               PointXd                              ///
//////////////////////////////////////////////////////////////////////////

using Point1d = double;
using Point2d = Eigen::Vector2d;
using Point3d = Eigen::Vector3d;

template<std::size_t N>
using PointNd = Eigen::Matrix<double, N, 1>;

//////////////////////////////////////////////////////////////////////////
///                               PointsMap                            ///
//////////////////////////////////////////////////////////////////////////

using Map1d  = Eigen::Map<Eigen::VectorXd>;
using CMap1d = Eigen::Map<const Eigen::VectorXd>;

//////////////////////////////////////////////////////////////////////////
///                              Points1d                              ///
//////////////////////////////////////////////////////////////////////////

using Points1d = std::vector<Point1d>;
using View1d   = std::span<Point1d>;
using CView1d  = std::span<const Point1d>;

//////////////////////////////////////////////////////////////////////////
///                              PointsXd                              ///
//////////////////////////////////////////////////////////////////////////

/**
 * @brief Шаблонный базовый класс для хранения разнесенных координат.
 * Хранит N векторов doubles одинакового размера.
 */
template<std::size_t N>
class PointsNd 
{
public:
    using size_type = std::size_t;

    PointsNd() = default;

    explicit PointsNd(size_type n) {
        resize(n);
    }

    size_type size() const noexcept {
        return _data[0].size();
    }

    bool empty() const noexcept {
        return _data[0].empty();
    }

    void reserve(size_type n) {
        for (auto& vec : _data) {
            vec.reserve(n);
        }
    }

    void resize(size_type n) {
        for (auto& vec : _data) {
            vec.resize(n);
        }
    }

    void clear() noexcept {
        for (auto& vec : _data) {
            vec.clear();
        }
    }

    // Доступ к внутреннему хранилищу по индексу компоненты
    Points1d& component(std::size_t idx) { return _data[idx]; }
    const Points1d& component(std::size_t idx) const { return _data[idx]; }

    // Доступ к внутреннему хранилищу как к вектору Eigen по индексу компоненты
    Map1d component_map(std::size_t idx) { return { _data[idx].data(), _data[idx].size() }; }
    CMap1d component_map(std::size_t idx) const { return { _data[idx].data(), _data[idx].size() }; }

    // Доступ к первому вектору как к span
    View1d args() { return component(0); }
    CView1d args() const { return component(0); }

private:
    std::array<Points1d, N> _data;
};

/**
 * @brief Прокси-структуры для удобного поэлементного доступа (SoA access)
 */
template <typename A, typename V>
struct Point2dProxy {
    A& arg;
    V& val;
};

using Point2dRef  = Point2dProxy<Point1d, Point1d>;
using CPoint2dRef = Point2dProxy<const Point1d, const Point1d>;

/**
 * @brief Класс для хранения набора точек D (args, vals).
 * Данные хранятся раздельно для лучшей локальности при обработке компонент.
 */
class Points2d : public PointsNd<2> 
{
public:
    using Base = PointsNd<2>;
    using value_type = Point2d;
    using size_type = typename Base::size_type;

    using Base::Base; // Наследуем конструкторы

    void push_back(double arg, double val);
    void push_back(const Point2d& point);

    View1d vals() { return component(1); }
    CView1d vals() const { return component(1); }

    // Поэлементный доступ
    Point2dRef operator[](size_t i) noexcept { return { args()[i], vals()[i] }; }
    CPoint2dRef operator[](size_t i) const noexcept { return { args()[i], vals()[i] }; }
};

 /**
 * @brief Прокси-структуры для удобного поэлементного доступа (SoA access)
 */
template <typename A, typename V1, typename V2>
struct Point3dProxy {
    A& arg;
    V1& val1;
    V2& val2;
};

using Point3dRef  = Point3dProxy<Point1d, Point1d, Point1d>;
using CPoint3dRef = Point3dProxy<const Point1d, const Point1d, const Point1d>;

/**
 * @brief Класс для хранения набора точек 3D (args, vals1, vals2).
 * Данные хранятся раздельно для лучшей локальности при обработке компонент.
 */
class Points3d : public PointsNd<3> 
{
public:
    using Base = PointsNd<3>;
    using value_type = Point3d;
    using size_type = typename Base::size_type;

    using Base::Base; // Наследуем конструкторы

    void push_back(double arg, double val1, double val2);
    void push_back(const Point3d& point);

    // Обёртки для удобного именования компонентов
    View1d vals1() { return component(1); }
    CView1d vals1() const { return component(1); }

    View1d vals2() { return component(2); }
    CView1d vals2() const { return component(2); }

    // Поэлементный доступ
    Point3dRef operator[](size_t i) noexcept { return { args()[i], vals1()[i], vals2()[i] }; }
    CPoint3dRef operator[](size_t i) const noexcept { return { args()[i], vals1()[i], vals2()[i] }; }
};

// Шаблонный класс для представления (view)
// T = double -> View2d (mutable)
// T = const double -> CView2d (immutable)
template<typename T>
class View2d_T 
{
public:
    using value_type = T;
    using size_type = std::size_t;
    using span_type = std::span<T>;
    
    View2d_T() = default;

    // Конструктор из изменяемого Points2d (работает только если T не const)
    template<typename U = T>
    explicit View2d_T(typename std::enable_if<!std::is_const<U>::value, Points2d&>::type pts)
        : _args(pts.args())
        , _vals(pts.vals()) {}

    // Конструктор из неизменяемого Points2d (работает всегда)
    explicit View2d_T(const Points2d& pts)
        : _args(pts.args())
        , _vals(pts.vals()) {}

    // Конструктор из изменяемого Points2d (работает только если T не const)
    template<typename U = T>
    explicit View2d_T(typename std::enable_if<!std::is_const<U>::value, Points2d&>::type pts, size_t n)
        : _args(pts.args().data(), n)
        , _vals(pts.vals().data(), n) {}

    // Конструктор из неизменяемого Points2d (работает всегда)
    explicit View2d_T(const Points2d& pts, size_t n)
        : _args(pts.args().data(), n)
        , _vals(pts.vals().data(), n) {}

    size_type size() const noexcept {
        return _args.size();
    }

    bool empty() const noexcept {
        return _args.empty();
    }

    span_type args() const { return _args; }
    span_type vals() const { return _vals; }

private:
    span_type _args;
    span_type _vals;
};

using View2d  = View2d_T<double>;
using CView2d = View2d_T<const double>;

} // namespace Skasp {

#endif /* POINTS_H_ */
