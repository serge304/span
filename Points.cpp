/*
 * Points.cpp
 *
 *  Created on: Sep 28, 2022
 *      Author: sergey
 */

#include "Points.h"

namespace Skasp {

void Points2d::push_back(double arg, double val) {
    component(0).push_back(arg);
    component(1).push_back(val);
}

void Points2d::push_back(const Point2d& point) {
    component(0).push_back(point.x());
    component(1).push_back(point.y());
}

void Points3d::push_back(double arg, double val1, double val2) {
    component(0).push_back(arg);
    component(1).push_back(val1);
    component(2).push_back(val2);
}

void Points3d::push_back(const Point3d& point) {
    component(0).push_back(point.x());
    component(1).push_back(point.y());
    component(2).push_back(point.z());
}

} // namespace Skasp { namespace Base {