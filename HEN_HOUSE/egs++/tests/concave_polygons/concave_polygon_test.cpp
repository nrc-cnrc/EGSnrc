/*
###############################################################################
#
#  EGSnrc egs++ test: concave polygons
#
#  This file is part of EGSnrc.
#
#  EGSnrc is free software: you can redistribute it and/or modify it under
#  the terms of the GNU Affero General Public License as published by the
#  Free Software Foundation, either version 3 of the License, or (at your
#  option) any later version.
#
#  EGSnrc is distributed in the hope that it will be useful, but WITHOUT ANY
#  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
#  FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for
#  more details.
#
#  You should have received a copy of the GNU Affero General Public License
#  along with EGSnrc. If not, see <http://www.gnu.org/licenses/>.
#
###############################################################################
*/

/*! \file concave_polygon_test.cpp
 *  \brief Check polygon shapes and EGS_2DPolygon for concave polygons.
 *
 * EGS_PolygonShape lost corners when it split a concave polygon into triangles,
 * or never finished. EGS_2DPolygon used memory that was already freed when no
 * side of the polygon is on its convex hull, as in a star.
 *
 * For each polygon, the test checks that
 *  - all points from the shape are inside the polygon,
 *  - the mean position and its variances agree with the exact values,
 *  - the area of the shape is that of the polygon,
 *  - EGS_2DPolygon::isInside agrees with counting the sides to the right.
 *
 * It also checks that polygons with crossing sides are refused, and that
 * EGS_2DPolygon ignores a side that goes there and back.
 *
 * Usage: concave_polygon_test [points per polygon] [number of random polygons]
 *                             [only this case]
 * Exit status 0 if all polygons pass.
 */

#include "egs_functions.h"
#include "egs_input.h"
#include "egs_math.h"
#include "egs_polygon.h"
#include "egs_rndm.h"
#include "egs_shapes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

using namespace std;

struct Point {
    double x, y;
};
typedef vector<Point> Polygon;

// Is the point inside? Counts the sides that a line from the point to the right
// crosses.
static bool inside(const Polygon &p, double x, double y) {
    bool in = false;
    for (size_t i = 0, j = p.size()-1; i < p.size(); j = i++) {
        if ((p[i].y > y) != (p[j].y > y) &&
                x < p[j].x + (p[i].x - p[j].x)*(y - p[j].y)/(p[i].y - p[j].y)) {
            in = !in;
        }
    }
    return in;
}

// The distance to the nearest side
static double distance(const Polygon &p, double x, double y) {
    double dmin = 1e30;
    for (size_t i = 0, j = p.size()-1; i < p.size(); j = i++) {
        double ux = p[i].x - p[j].x, uy = p[i].y - p[j].y, vx = x - p[j].x, vy = y - p[j].y;
        double u2 = ux*ux + uy*uy, s = u2 > 0 ? min(1., max(0., (ux*vx + uy*vy)/u2)) : 0;
        dmin = min(dmin, hypot(vx - s*ux, vy - s*uy));
    }
    return dmin;
}

static EGS_BaseShape *createShape(const Polygon &p) {
    string content = ":start shape:\nlibrary = egs_polygon_shape\npoints =";
    for (const Point &q : p) {
        char buf[64];
        snprintf(buf, sizeof(buf), " %.15g %.15g", q.x, q.y);
        content += buf;
    }
    content += "\n:stop shape:\n";
    EGS_Input input;
    input.setContentFromString(content);
    EGS_Input *ishape = input.takeInputItem("shape");
    EGS_BaseShape *shape = EGS_BaseShape::createShape(ishape);
    delete ishape;
    return shape;
}

static vector<EGS_2DVector> vectors(const Polygon &p) {
    vector<EGS_2DVector> points;
    for (const Point &q : p) {
        points.push_back(EGS_2DVector(q.x, q.y));
    }
    return points;
}

// Returns an empty string if the polygon passes
static string check(const Polygon &p, int n, EGS_RandomGenerator *rndm) {

    // the exact area, mean position and variances
    double a = 0, mx = 0, my = 0, mxx = 0, myy = 0;
    double xmin = p[0].x, xmax = xmin, ymin = p[0].y, ymax = ymin;
    const double x0 = p[0].x, y0 = p[0].y;   // for less rounding
    for (size_t i = 0; i < p.size(); i++) {
        const Point &q = p[(i+1)%p.size()];
        double ax = p[i].x - x0, ay = p[i].y - y0, bx = q.x - x0, by = q.y - y0;
        double c = ax*by - bx*ay;
        a += c/2;
        mx += c*(ax + bx)/6;
        my += c*(ay + by)/6;
        mxx += c*(ax*ax + ax*bx + bx*bx)/12;
        myy += c*(ay*ay + ay*by + by*by)/12;
        xmin = min(xmin, p[i].x);
        xmax = max(xmax, p[i].x);
        ymin = min(ymin, p[i].y);
        ymax = max(ymax, p[i].y);
    }
    mx /= a;
    my /= a;
    double vx = mxx/a - mx*mx, vy = myy/a - my*my;
    const double tol = 100*sqrt((double)epsilon);
    string result;

    // the shape
    EGS_BaseShape *shape = createShape(p);
    if (!shape) {
        return " no shape";
    }
    if (fabs(shape->area() - fabs(a)) > tol*fabs(a)) {
        result += " area";
    }
    double sx = 0, sy = 0, sxx = 0, syy = 0;
    int nout = 0;
    for (int i = 0; i < n; i++) {
        EGS_Vector v = shape->getRandomPoint(rndm);
        if (!inside(p, v.x, v.y) && distance(p, v.x, v.y) > tol) {
            nout++;
        }
        double dx = v.x - x0 - mx, dy = v.y - y0 - my;
        sx += dx;
        sy += dy;
        sxx += dx*dx;
        syy += dy*dy;
    }
    EGS_Object::deleteObject(shape);
    if (nout) {
        char buf[64];
        snprintf(buf, sizeof(buf), " %.1f%% of the points outside", 100.*nout/n);
        result += buf;
    }
    // the square of a distance has a variance below that of a two-point distribution
    double ex = sqrt(vx/n), ey = sqrt(vy/n);
    if (fabs(sx/n) > 5*ex || fabs(sy/n) > 5*ey ||
            fabs(sxx/n - vx) > 5*ex*(xmax - xmin) || fabs(syy/n - vy) > 5*ey*(ymax - ymin)) {
        result += " distribution";
    }

    // EGS_2DPolygon
    vector<EGS_2DVector> points = vectors(p);
    EGS_2DPolygon polygon(points);
    int nwrong = 0;
    for (int i = 0; i < n; i++) {
        double x = xmin + (xmax - xmin)*rndm->getUniform(), y = ymin + (ymax - ymin)*rndm->getUniform();
        if (polygon.isInside(EGS_2DVector(x, y)) != inside(p, x, y) && distance(p, x, y) > tol) {
            nwrong++;
        }
    }
    if (nwrong) {
        result += " isInside";
    }
    return result;
}

// In place of the function that ends the program
static void throwFatal(const char *, ...) {
    throw 1;
}

// Is a polygon with crossing sides refused?
static bool isRefused(const Polygon &p, bool as_shape) {
    EGS_InfoFunction fatal = egsFatal;
    egsFatal = throwFatal;
    bool refused = false;
    try {
        if (as_shape) {
            EGS_Object::deleteObject(createShape(p));
        }
        else {
            vector<EGS_2DVector> points = vectors(p);
            EGS_2DPolygon polygon(points);
        }
    }
    catch (int) {
        refused = true;
    }
    egsFatal = fatal;
    return refused;
}

static mt19937_64 random_engine(1);

static double uniform(double a, double b) {
    return a + (b - a)*uniform_real_distribution<double>(0, 1)(random_engine);
}

// A polygon with a random radius at each corner. The angle between two corners
// is below 180 degrees, so that the sides do not cross.
static Polygon randomRadii() {
    int n = 4 + random_engine()%10;
    vector<double> phi(n);
    double gap;
    do {
        for (double &f : phi) {
            f = uniform(0, 2*M_PI);
        }
        sort(phi.begin(), phi.end());
        gap = phi[0] + 2*M_PI - phi[n-1];
        for (int i = 1; i < n; i++) {
            gap = max(gap, phi[i] - phi[i-1]);
        }
    }
    while (gap > 2.8);
    Polygon p;
    for (double f : phi) {
        double r = uniform(0.2, 1.2);
        p.push_back({r*cos(f), r*sin(f)});
    }
    return p;
}

// Columns of random heights, turned by a random angle. Columns of the same
// height give corners on a straight line.
static Polygon randomColumns() {
    int n = 2 + random_engine()%6;
    Polygon q;
    q.push_back({0, 0});
    q.push_back({(double)n, 0});
    for (int i = n-1; i >= 0; i--) {
        double h = 1 + random_engine()%5;
        q.push_back({i+1., h});
        q.push_back({(double)i, h});
    }
    double f = random_engine()%2 ? uniform(0, 2*M_PI) : 0;
    Polygon p;
    for (const Point &a : q) {
        Point b = {a.x*cos(f) - a.y*sin(f), a.x*sin(f) + a.y*cos(f)};
        if (p.empty() || hypot(b.x - p.back().x, b.y - p.back().y) > 1e-6) {
            p.push_back(b);
        }
    }
    return p;
}

int main(int argc, char **argv) {

    int n = argc > 1 ? atoi(argv[1]) : 20000;
    int nrandom = argc > 2 ? atoi(argv[2]) : 500;
    int only = argc > 3 ? atoi(argv[3]) : -1;
    EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG(1);

    vector<pair<string,Polygon> > cases = {
        {"square", {{0,0}, {1,0}, {1,1}, {0,1}}},
        {"square, first corner repeated", {{0,0}, {1,0}, {1,1}, {0,1}, {0,0}}},
        {"square with a corner on a side", {{0,0}, {0.5,0}, {1,0}, {1,1}, {0,1}}},
        {"arrow", {{0,0}, {2,1}, {0,2}, {0.7,1}}},
        {"L", {{0,0}, {2,0}, {2,1}, {1,1}, {1,2}, {0,2}}},
        {"L, other first corner", {{2,1}, {1,1}, {1,2}, {0,2}, {0,0}, {2,0}}},
        {"L, clockwise", {{0,2}, {1,2}, {1,1}, {2,1}, {2,0}, {0,0}}},
        {"U", {{0,0}, {3,0}, {3,3}, {2,3}, {2,1}, {1,1}, {1,3}, {0,3}}},
        {"T", {{1,0}, {2,0}, {2,2}, {3,2}, {3,3}, {0,3}, {0,2}, {1,2}}},
        {"comb", {{0,0}, {5,0}, {5,3}, {4,3}, {4,1}, {3,1}, {3,3}, {2,3}, {2,1}, {1,1}, {1,3}, {0,3}}}
    };
    Polygon star;
    for (int i = 0; i < 10; i++) {
        double r = i%2 ? 0.4 : 1, f = 0.1 + M_PI*i/5;
        star.push_back({r*cos(f), r*sin(f)});
    }
    cases.push_back({"star", star});
    size_t nfixed = cases.size();
    for (int i = 0; i < nrandom; i++) {
        Polygon p = i%2 ? randomRadii() : randomColumns();
        if (random_engine()%2) {
            reverse(p.begin(), p.end());
        }
        rotate(p.begin(), p.begin() + random_engine()%p.size(), p.end());
        cases.push_back({string("random ") + (i%2 ? "radii " : "columns ") + to_string(i), p});
    }

    int nfail = 0, nfail_random = 0;
    for (size_t i = 0; i < cases.size(); i++) {
        if (only >= 0 && (int)i != only) {
            continue;
        }
        string result = check(cases[i].second, n, rndm);
        if (!result.empty()) {
            nfail++;
            nfail_random += i >= nfixed;
        }
        if (i < nfixed || !result.empty()) {
            printf("%-34s %s%s\n", cases[i].first.c_str(), result.empty() ? "ok" : "FAILED:", result.c_str());
        }
    }
    if (only < 0) {
        printf("%d of %d random polygons ok\n", nrandom - nfail_random, nrandom);

        auto report = [&](const char *name, bool ok) {
            nfail += !ok;
            printf("%-34s %s\n", name, ok ? "ok" : "FAILED");
        };
        const Polygon crossing = {{0,0}, {2,2}, {2,0}, {0,1}};
        report("crossing sides, shape", isRefused(crossing, true));
        report("crossing sides, EGS_2DPolygon", isRefused(crossing, false));
        Polygon pentagram;
        for (int i = 0; i < 5; i++) {
            pentagram.push_back({cos(0.8*M_PI*i), sin(0.8*M_PI*i)});
        }
        report("pentagram, shape", isRefused(pentagram, true));

        vector<EGS_2DVector> points = vectors({{0,0}, {4,0}, {4,4}, {2,4}, {2,2}, {2,4}, {0,4}});
        EGS_2DPolygon slit(points);
        report("side there and back, EGS_2DPolygon", slit.isInside(EGS_2DVector(1,1)) &&
               slit.isInside(EGS_2DVector(3,3)) && !slit.isInside(EGS_2DVector(5,1)));
    }
    printf("%s\n", nfail ? "Some polygons FAILED" : "All polygons passed");
    return nfail ? 1 : 0;
}
