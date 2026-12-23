/*
###############################################################################
#
#  EGSnrc egs++ test: control points of dynamic objects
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

/*! \file dynamic_motion_test.cpp
 *  \brief Check the motion of dynamic shapes, geometries and sources.
 *
 * The position at a time index between two control points must be the
 * interpolated one. The test covers control points with 6 and 7 values, a first
 * control point after the start, two control points at the same time, a time
 * index of exactly 1, and transformations in the definitions of the shapes.
 *
 * Usage: dynamic_motion_test [only this case]
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_base_geometry.h"
#include "egs_base_source.h"
#include "egs_input.h"
#include "egs_math.h"
#include "egs_rndm.h"
#include "egs_shapes.h"
#include "egs_transformations.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using namespace std;

// A source at the origin with given time indices, in place of a phase-space file
class TimedSource : public EGS_BaseSource {
public:
    TimedSource(const vector<EGS_Float> &t) : EGS_BaseSource(), times(t), next(0) {
        otype = "IAEA_PhspSource";
    };
    EGS_Object *createObject(EGS_Input *input) {
        vector<EGS_Float> t;
        input->getInput("times", t);
        TimedSource *source = new TimedSource(t);
        source->setName(input);
        return source;
    };
    EGS_I64 getNextParticle(EGS_RandomGenerator *, int &q, int &latch, EGS_Float &E,
                            EGS_Float &wt, EGS_Vector &x, EGS_Vector &u) {
        q = latch = 0;
        E = wt = 1;
        x = EGS_Vector();
        u = EGS_Vector(0, 0, 1);
        setTimeIndex(times[next++ % times.size()]);
        return next;
    };
    EGS_Float getEmax() const {
        return 1;
    };
    EGS_Float getFluence() const {
        return next;
    };
private:
    vector<EGS_Float> times;
    size_t next;
};

// Holds the time index
class Application : public EGS_Application {
public:
    Application(int argc, char **argv) : EGS_Application(argc, argv) {
        source = new TimedSource({0});
    };
};

struct ControlPoint {
    double time;
    EGS_Vector shift;
    double a, b, c;       // rotations about x, y and z in degrees
};

static const EGS_Vector start(1, 2, 3);     // the position without motion
static EGS_Application *app;
static EGS_RandomGenerator *rndm;

static string block(const string &name, const string &content) {
    return ":start " + name + ":\n" + content + "\n:stop " + name + ":\n";
}

static string motion(const vector<string> &points) {
    string content;
    for (const string &p : points) {
        content += "control point = " + p + "\n";
    }
    return block("motion", content);
}

// The expected position. If the control points have 6 values, the rotations are
// about x and then about z.
static EGS_Vector expected(const vector<ControlPoint> &p, double time, bool six = false,
                           const EGS_Vector &x = start) {
    size_t i = 1;
    while (i < p.size()-1 && time > p[i].time) {
        i++;
    }
    double f = max(0., (time - p[i-1].time)/(p[i].time - p[i-1].time)), rad = M_PI/180;
    EGS_RotationMatrix rx = EGS_RotationMatrix::rotX((p[i-1].a + f*(p[i].a - p[i-1].a))*rad);
    EGS_RotationMatrix ry = EGS_RotationMatrix::rotY((p[i-1].b + f*(p[i].b - p[i-1].b))*rad);
    EGS_RotationMatrix rz = EGS_RotationMatrix::rotZ((p[i-1].c + f*(p[i].c - p[i-1].c))*rad);
    EGS_Vector shift = p[i-1].shift + (p[i].shift - p[i-1].shift)*f;
    return (six ? rz*rx : rx*ry*rz)*x + shift;
}

static bool same(const EGS_Vector &a, const EGS_Vector &b) {
    return (a - b).length() < 1e-4;
}

static EGS_BaseShape *createShape(string content) {
    content = block("shape", content);
    EGS_Input input;
    input.setContentFromString(content);
    EGS_Input *i = input.takeInputItem("shape");
    EGS_BaseShape *shape = EGS_BaseShape::createShape(i);
    delete i;
    return shape;
}

static const string point = block("shape", "library = egs_point_shape\nposition = 1 2 3");

static EGS_BaseShape *dynamicPoint(const vector<string> &points) {
    return createShape("library = egs_dynamic_shape\n" + point + motion(points));
}

// The point of the shape at a time index
static EGS_Vector at(EGS_BaseShape *shape, double time) {
    app->setTimeIndex(time);
    return shape->getRandomPoint(rndm);
}

// A small sphere at the start position, with motion
static EGS_BaseGeometry *dynamicSphere(const vector<string> &points) {
    static int n = 0;
    string sphere = "sphere" + to_string(n), name = "dynamic" + to_string(n);
    n++;
    string content = block("geometry definition",
                           block("geometry", "library = egs_spheres\nname = " + sphere +
                                 "\nmidpoint = 1 2 3\nradii = 0.001") +
                           block("geometry", "library = egs_dynamic_geometry\nname = " + name +
                                 "\nbase geometry = " + sphere + "\n" + motion(points)) +
                           "simulation geometry = " + name);
    EGS_Input input;
    input.setContentFromString(content);
    return EGS_BaseGeometry::createGeometry(&input);
}

static bool isAt(EGS_BaseGeometry *g, const EGS_Vector &x) {
    return g->isWhere(x) == 0 && g->isWhere(x + EGS_Vector(0.01, 0, 0)) < 0;
}

static bool isAt(EGS_BaseGeometry *g, double time, const EGS_Vector &x) {
    app->setTimeIndex(time);
    g->getNextGeom(rndm);
    return isAt(g, x);
}

// A source at the origin with these time indices, with motion
static EGS_BaseSource *dynamicSource(const string &times, const string &options, const vector<string> &points) {
    static int n = 0;
    if (!n) {
        EGS_BaseSource::addKnownSource(new TimedSource({0}));
    }
    string name = "dynamic" + to_string(n++);
    string content = block("source definition",
                           block("source", "type = IAEA_PhspSource\nname = base_" + name + "\ntimes = " + times) +
                           block("source", "library = egs_dynamic_source\nname = " + name + "\nbase source = base_" +
                                 name + "\n" + options + motion(points)) +
                           "simulation source = " + name);
    EGS_Input input;
    input.setContentFromString(content);
    return EGS_BaseSource::createSource(&input);
}

static EGS_Vector nextPosition(EGS_BaseSource *source) {
    int q, latch;
    EGS_Float E, wt;
    EGS_Vector x, u;
    source->getNextParticle(rndm, q, latch, E, wt, x, u);
    return x;
}

int main(int argc, char **argv) {

    const char *args[] = {argv[0], "-e", ".", "-H", "."};
    app = new Application(5, (char **)args);
    rndm = EGS_RandomGenerator::defaultRNG(1);
    int only = argc > 1 ? atoi(argv[1]) : -1;

    // motion with all rotations, times are normalized to the last one
    const vector<string> all = {"0 0 0 0 10 20 30", "1 1 2 3 40 -50 60", "4 -3 0 5 0 90 200"};
    const vector<ControlPoint> pall = {{0, EGS_Vector(0,0,0), 10, 20, 30}, {0.25, EGS_Vector(1,2,3), 40, -50, 60},
        {1, EGS_Vector(-3,0,5), 0, 90, 200}
    };
    // the same without the rotation about y
    const vector<string> six = {"0 0 0 0 10 30", "1 1 2 3 40 60", "4 -3 0 5 0 200"};
    // a jump at the time index 0.5
    const vector<string> jump = {"0 0 0 0 0 0 0", "0.5 1 0 0 0 0 0", "0.5 5 0 0 0 0 0", "1 6 0 0 0 0 0"};
    // starts at the time index 0.2, with x = 10*time index
    const vector<string> late = {"0.2 2 0 0 0 0 0", "1 10 0 0 0 0 0"};
    // also starts at the time index 0.2, with a jump
    const vector<string> late_jump = {"0.2 2 0 0 0 0 0", "0.2 5 0 0 0 0 0", "1 10 0 0 0 0 0"};
    const string moved = block("transformation", "translation = 3 1 -2\nrotation = 0.3 -0.5 1.1");
    const EGS_AffineTransform t(EGS_RotationMatrix(0.3, -0.5, 1.1), EGS_Vector(3, 1, -2));
    const vector<double> times = {0, 0.1, 0.25, 0.6, 0.999};

    // Samples the time index. The function moves an object and returns the time
    // index, or -1 if the object is not where it should be then. The mean must be
    // that of times between t0 and 1.
    auto sampled = [&](double t0, function<double()> next) {
        const int n = 10000;
        double sum = 0;
        for (int i = 0; i < n; i++) {
            app->setTimeIndex(-1);
            double time = next();
            if (time < t0) {
                return false;
            }
            sum += time;
        }
        return fabs(sum/n - (1 + t0)/2) < 5*(1 - t0)/sqrt(12.*n);
    };

    vector<pair<string,function<bool()> > > cases = {
        {
            "shape, 7 values", [&]() {
                EGS_BaseShape *s = dynamicPoint(all);
                bool ok = true;
                for (double time : times) {
                    ok = ok && same(at(s, time), expected(pall, time));
                }
                return ok;
            }
        },
        {
            "shape, 6 values", [&]() {
                EGS_BaseShape *s = dynamicPoint(six);
                bool ok = true;
                for (double time : times) {
                    ok = ok && same(at(s, time), expected(pall, time, true));
                }
                return ok;
            }
        },
        {
            "shape, time index 1", [&]() {
                return same(at(dynamicPoint(all), 1), expected(pall, 1));
            }
        },
        {
            "shape, two control points at the same time", [&]() {
                EGS_BaseShape *s = dynamicPoint(jump);
                return same(at(s, 0.25), start + EGS_Vector(0.5,0,0)) && same(at(s, 0.75), start + EGS_Vector(5.5,0,0));
            }
        },
        {
            "shape, before the first control point", [&]() {
                EGS_BaseShape *s = dynamicPoint(late);
                EGS_BaseShape *sj = dynamicPoint(late_jump);
                return same(at(s, 0.1), start + EGS_Vector(2,0,0)) && same(at(s, 0.6), start + EGS_Vector(6,0,0)) &&
                same(at(sj, 0.1), start + EGS_Vector(2,0,0)) && same(at(sj, 0.6), start + EGS_Vector(7.5,0,0));
            }
        },
        {
            "shape, sampled time index, late start", [&]() {
                EGS_BaseShape *s = dynamicPoint(late);
                return sampled(0, [&]() {
                    EGS_Vector x = s->getRandomPoint(rndm);
                    double time = app->getTimeIndex();
                    return same(x, start + EGS_Vector(max(2.,10*time),0,0)) ? time : -1;
                });
            }
        },
        {
            "shape, transformation of the base shape", [&]() {
                EGS_BaseShape *s = createShape("library = egs_dynamic_shape\n" +
                                               block("shape", "library = egs_box_shape\nbox size = 1e-6\n" + moved) + motion(all));
                return same(at(s, 0.6), expected(pall, 0.6, false, t*EGS_Vector()));
            }
        },
        {
            "shape, own transformation", [&]() {
                EGS_BaseShape *s = createShape("library = egs_dynamic_shape\n" + point + motion(all) + moved);
                return same(at(s, 0.6), t*expected(pall, 0.6));
            }
        },
        {
            "shape, dynamic base shape", [&]() {
                EGS_BaseShape *s = createShape("library = egs_dynamic_shape\n" +
                                               block("shape", "library = egs_dynamic_shape\n" + point + motion(jump)) + motion(all));
                return same(at(s, 0.6), expected(pall, 0.6, false, start + EGS_Vector(5.2,0,0)));
            }
        },
        {
            "shape, directions", [&]() {
                // directions to a small circle, with a transformation and motion
                const string circle = "library = egs_circle\nradius = 0.0001\nmidpoint = 1 2\n";
                EGS_BaseShape *s = createShape("library = egs_dynamic_shape\n" + block("shape", circle) + motion(all) + moved);
                EGS_Vector x(20, 10, -30), center(t*expected(pall, 0.6, false, EGS_Vector(1,2,0))), u;
                EGS_Float wt;
                app->setTimeIndex(0.6);
                s->getPointSourceDirection(x, rndm, u, wt);
                // the solid angle is that from the source relative to the circle
                EGS_Vector n = t*expected(pall, 0.6, false, EGS_Vector(1,2,1)) - center, d = center - x;
                double omega = M_PI*1e-8*fabs(n*d)/pow(d.length(), 3);
                return same(u, d*(1/d.length())) && fabs(wt/omega - 1) < 1e-3;
            }
        },
        {
            "shape, area", [&]() {
                EGS_BaseShape *s = createShape("library = egs_dynamic_shape\n" +
                                               block("shape", "library = egs_circle\nradius = 2") + motion(all));
                return fabs(s->area() - 4*M_PI) < 1e-4;
            }
        },
        {
            "geometry, 7 values", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(all);
                bool ok = true;
                for (double time : times) {
                    ok = ok && isAt(g, time, expected(pall, time));
                }
                return ok;
            }
        },
        {
            "geometry, 6 values", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(six);
                bool ok = true;
                for (double time : times) {
                    ok = ok && isAt(g, time, expected(pall, time, true));
                }
                return ok;
            }
        },
        {
            "geometry, time index 1", [&]() {
                return isAt(dynamicSphere(all), 1, expected(pall, 1));
            }
        },
        {
            "geometry, position in egs_view at time index 1", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(all);
                g->updatePosition(1);
                return isAt(g, expected(pall, 1));
            }
        },
        {
            "geometry, two control points at the same time", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(jump);
                return isAt(g, 0.25, start + EGS_Vector(0.5,0,0)) && isAt(g, 0.75, start + EGS_Vector(5.5,0,0));
            }
        },
        {
            "geometry, before the first control point", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(late);
                return isAt(g, start + EGS_Vector(2,0,0)) && isAt(g, 0.1, start + EGS_Vector(2,0,0)) &&
                isAt(g, 0.6, start + EGS_Vector(6,0,0)) &&
                isAt(dynamicSphere(late_jump), 0.1, start + EGS_Vector(2,0,0));
            }
        },
        {
            "geometry, sampled time index, late start", [&]() {
                EGS_BaseGeometry *g = dynamicSphere(late);
                return sampled(0, [&]() {
                    g->getNextGeom(rndm);
                    double time = app->getTimeIndex();
                    return isAt(g, start + EGS_Vector(max(2.,10*time),0,0)) ? time : -1;
                });
            }
        },
        {
            "source, sampled time index, late start", [&]() {
                EGS_BaseSource *s = dynamicSource("-1", "", {"0.2 0 0 0 0 0 0 0.2", "9 0 0 0 0 0 0 1"});
                // x goes from 0.2 to 9, the time index from 0.2 to 1
                return s && sampled(0.2, [&]() {
                    double x = nextPosition(s).x, time = s->getTimeIndex();
                    return fabs(x - (0.2 + 8.8*(time - 0.2)/0.8)) < 1e-4 ? time : -1;
                });
            }
        },
        {
            "source, time index from the base source", [&]() {
                // the first particle is before the first control point
                EGS_BaseSource *s = dynamicSource("0.1 0.2 0.6 1", "synchronize motion = yes\n",
                {"2 0 0 0 0 0 0 0.2", "10 0 0 0 0 0 0 1"});
                bool ok = s;
                for (int i = 0; i < 2 && ok; i++) {
                    ok = same(nextPosition(s), EGS_Vector(2,0,0)) && same(nextPosition(s), EGS_Vector(6,0,0)) &&
                         same(nextPosition(s), EGS_Vector(10,0,0));
                }
                return ok;
            }
        }
    };

    int nfail = 0, ncase = 0;
    for (size_t i = 0; i < cases.size(); i++) {
        if (only >= 0 && (int)i != only) {
            continue;
        }
        bool ok = cases[i].second();
        ncase++;
        nfail += !ok;
        printf("%-48s %s\n", cases[i].first.c_str(), ok ? "ok" : "FAILED");
        fflush(stdout);
    }
    printf("%d of %d cases passed\n", ncase - nfail, ncase);
    return nfail ? 1 : 0;
}
