/*
###############################################################################
#
#  EGSnrc egs++ test: time index of sources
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

/*
 * The time index of a particle has to be the one that was used for its position,
 * also if the particle comes from a source inside of other sources. Then dynamic
 * geometries are at the right position for this particle. The test covers
 *
 *  - sources that modify or select the particles of other sources,
 *  - dynamic sources with a dynamic shape or source inside,
 *  - recycled particles of an IAEA phase-space file,
 *  - the definition of a source inside of another one, and wrong names.
 *
 * Usage: source_time_index_test [only this case]
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_base_geometry.h"
#include "egs_base_source.h"
#include "egs_input.h"
#include "egs_math.h"
#include "egs_rndm.h"
#include "egs_transformations.h"
#include "iaea_phsp.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using namespace std;

// A source at x = 0 with given time indices, in place of a phase-space file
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
    void containsDynamic(bool &hasdynamic) {
        hasdynamic = true;
    };
private:
    vector<EGS_Float> times;
    size_t next;
};

struct Particle {
    EGS_Vector x;
    double time;
};

// Gets particles from a source as in a simulation
class Application : public EGS_Application {
public:
    Application(int argc, char **argv) : EGS_Application(argc, argv) {
        // The radionuclide source looks for the region of a particle
        string box = ":start geometry definition:\n:start geometry:\nlibrary = egs_box\n"
                     "name = box\nbox size = 1000\n:stop geometry:\n"
                     "simulation geometry = box\n:stop geometry definition:\n";
        EGS_Input input;
        input.setContentFromString(box);
        geometry = EGS_BaseGeometry::createGeometry(&input);
    };
    Particle next(EGS_BaseSource *s) {
        source = s;
        int q, latch;
        EGS_Float E, wt;
        EGS_Vector x, u;
        setTimeIndex(-1);
        source->getNextParticle(rng, q, latch, E, wt, x, u);
        return {x, getTimeIndex()};
    };
    EGS_RandomGenerator *rng;
};

static Application *app;

static string block(const string &name, const string &content) {
    return ":start " + name + ":\n" + content + "\n:stop " + name + ":\n";
}

static string source(const string &library, const string &name, const string &content) {
    return block("source", "library = " + library + "\nname = " + name + "\n" + content);
}

// Creates sources and returns the last one
static EGS_BaseSource *create(const string &sources, const string &name) {
    EGS_Input input;
    string content = block("source definition", sources + "simulation source = " + name);
    input.setContentFromString(content);
    return EGS_BaseSource::createSource(&input);
}

static const string energy = "charge = 0\n" + block("spectrum", "type = monoenergetic\nenergy = 1");

// Two photons after most decays
static const string cobalt = block("spectrum", "type = radionuclide\nnuclide = Co-60\natomic relaxations = off");

static string pointSource(const string &name, const string &position) {
    return source("egs_point_source", name, "position = " + position + "\n" + energy);
}

static string timedSource(const string &name, const string &times) {
    return block("source", "type = IAEA_PhspSource\nname = " + name + "\ntimes = " + times);
}

// Moves a source by 10*(time index) along x
static string dynamicSource(const string &name, const string &base, const string &options = "") {
    return source("egs_dynamic_source", name, base + "\n" + options +
                  block("motion", "control point = 0 0 0 0 0 0 0 0\ncontrol point = 10 0 0 0 0 0 0 1"));
}

// A source with a shape that moves by 10*(time index) along y
static string shapeSource(const string &name) {
    return source("egs_isotropic_source", name, energy + block("shape", "library = egs_dynamic_shape\n" +
            block("shape", "library = egs_point_shape\nposition = 0 0 0") +
            block("motion", "control point = 0 0 0 0 0 0 0\ncontrol point = 1 0 10 0 0 0 0")));
}

static string transformedSource(const string &name, const string &base) {
    return source("egs_transformed_source", name, base + "\n" + block("transformation", "translation = 0 0 5"));
}

static string spreadSource(const string &name, const string &base) {
    return source("egs_angular_spread_source", name, base + "\nsigma = 1");
}

static bool same(double a, double b) {
    return fabs(a - b) < 1e-5;
}

static bool contains(EGS_BaseSource *s) {
    bool dynamic = false;
    s->containsDynamic(dynamic);
    return dynamic;
}

// Are these the time indices of the next particles, repeated?
static bool hasTimes(EGS_BaseSource *s, const vector<double> &times) {
    bool ok = s;
    for (size_t i = 0; i < 3*times.size() && ok; i++) {
        ok = same(app->next(s).time, times[i % times.size()]);
    }
    return ok;
}

// Checks the position for the time index of many particles. The time indices are
// sampled, so their mean must be 1/2.
static bool follows(EGS_BaseSource *s, function<EGS_Vector(double)> position) {
    const int n = 10000;
    double sum = 0;
    for (int i = 0; i < n; i++) {
        Particle p = s ? app->next(s) : Particle{EGS_Vector(), -1};
        if (p.time < 0 || p.time > 1 || (p.x - position(p.time)).length() > 1e-4) {
            return false;
        }
        sum += p.time;
    }
    return fabs(sum/n - 0.5) < 5/sqrt(12.*n);
}

// Writes an IAEA phase-space file with a photon and an electron
static void writePhaseSpace(const string &file, const vector<float> &times) {
    IAEA_I32 id = 1, access = 2, result, n_float = 1, n_long = 0, index = 0, type = 0;
    string name = file;
    iaea_new_source(&id, &name[0], &access, &result, name.size());
    iaea_set_extra_numbers(&id, &n_float, &n_long);
    iaea_set_type_extrafloat_variable(&id, &index, &type);
    for (size_t i = 0; i < times.size(); i++) {
        IAEA_I32 n_stat = 1, q = 1 + i % 2;
        IAEA_Float E = 1, wt = 1, x = i, y = 0, z = 0, u = 0, v = 0, w = 1, time = times[i];
        iaea_write_particle(&id, &n_stat, &q, &E, &wt, &x, &y, &z, &u, &v, &w, &time, 0);
    }
    IAEA_I64 n = times.size();
    iaea_set_total_original_particles(&id, &n);
    iaea_update_header(&id, &result);
    iaea_destroy_source(&id, &result);
}

int main(int argc, char **argv) {

    // The radionuclide source needs the spectra in HEN_HOUSE
    const char *hen_house = getenv("HEN_HOUSE");
    const char *args[] = {argv[0], "-e", ".", "-H", hen_house ? hen_house : "."};
    app = new Application(5, (char **)args);
    app->rng = EGS_RandomGenerator::defaultRNG(1);
    int only = argc > 1 ? atoi(argv[1]) : -1;
    EGS_BaseSource::addKnownSource(new TimedSource({0}));

    vector<pair<string,function<bool()> > > cases = {
        {
            "transformed source", [&]() {
                EGS_BaseSource *s = create(timedSource("a1", "0.1 0.6") + transformedSource("a", "source name = a1"), "a");
                return hasTimes(s, {0.1, 0.6}) && contains(s) && same(app->next(s).x.z, 5);
            }
        },
        {
            "angular spread source", [&]() {
                EGS_BaseSource *s = create(timedSource("b1", "0.1 0.6") + spreadSource("b", "source name = b1"), "b");
                return hasTimes(s, {0.1, 0.6}) && contains(s);
            }
        },
        {
            "source collection", [&]() {
                // The second source has no time index
                EGS_BaseSource *s = create(timedSource("c1", "0.3") + pointSource("c2", "1 0 0") +
                                           source("egs_source_collection", "c", "source names = c1 c2\nweights = 1 1"), "c");
                bool ok = s && contains(s), found[2] = {false, false};
                for (int i = 0; i < 100 && ok; i++) {
                    Particle p = app->next(s);
                    bool second = p.x.x > 0.5;
                    found[second] = true;
                    ok = same(p.time, second ? -1 : 0.3);
                }
                return ok && found[0] && found[1];
            }
        },
        {
            "transformed collection of dynamic sources", [&]() {
                EGS_BaseSource *s = create(pointSource("d1", "0 0 0") + dynamicSource("d2", "base source = d1") +
                                           shapeSource("d3") + source("egs_source_collection", "d4",
                                               "source names = d2 d3\nweights = 1 1") + transformedSource("d", "source name = d4"), "d");
                bool ok = s;
                for (int i = 0; i < 1000 && ok; i++) {
                    Particle p = app->next(s);
                    ok = p.time >= 0 && same(p.x.x + p.x.y, 10*p.time) && same(p.x.z, 5);
                }
                return ok;
            }
        },
        {
            "radionuclide source, dynamic base source", [&]() {
                // Both photons of a decay have the same position and time index
                EGS_BaseSource *s = create(pointSource("e1", "0 0 0") + dynamicSource("e2", "base source = e1") +
                                           source("egs_radionuclide_source", "e", "base source = e2\n" +
                                                  cobalt), "e");
                return s && contains(s) && follows(s, [](double t) {
                    return EGS_Vector(10*t, 0, 0);
                });
            }
        },
        {
            "radionuclide source, dynamic shape", [&]() {
                EGS_BaseSource *s = create(shapeSource("f1") + source("egs_radionuclide_source", "f", "base source = f1\n" +
                    cobalt), "f");
                return follows(s, [](double t) {
                    return EGS_Vector(0, 10*t, 0);
                });
            }
        },
        {
            "dynamic source", [&]() {
                // The time index is the random number after those of the base source
                EGS_BaseSource *s = create(pointSource("g1", "0 0 0") + dynamicSource("g", "base source = g1"), "g");
                bool ok = follows(s, [](double t) {
                    return EGS_Vector(10*t, 0, 0);
                });
                EGS_RandomGenerator *rng = app->rng, *copy = rng->getCopy();
                app->rng = copy;
                app->next(EGS_BaseSource::getSource("g1"));
                double expected = copy->getUniform();
                app->rng = rng;
                return ok && same(app->next(s).time, expected);
            }
        },
        {
            "dynamic source, dynamic shape", [&]() {
                return follows(create(shapeSource("h1") + dynamicSource("h", "base source = h1"), "h"), [](double t) {
                    return EGS_Vector(10*t, 10*t, 0);
                });
            }
        },
        {
            "transformed dynamic source, dynamic shape", [&]() {
                return follows(create(shapeSource("i1") + transformedSource("i2", "source name = i1") +
                                      dynamicSource("i3", "base source = i2") + transformedSource("i", "source name = i3"), "i"),
                [](double t) {
                    return EGS_Vector(10*t, 10*t, 10);
                });
            }
        },
        {
            "dynamic source, dynamic base source", [&]() {
                return follows(create(pointSource("j1", "0 0 0") + dynamicSource("j2", "base source = j1") +
                dynamicSource("j", "base source = j2"), "j"), [](double t) {
                    return EGS_Vector(20*t, 0, 0);
                });
            }
        },
        {
            "dynamic source, radionuclide source, dynamic shape", [&]() {
                // The base source only gives a new time index for the first photon of a decay
                return follows(create(shapeSource("u1") + source("egs_radionuclide_source", "u2", "base source = u1\n" +
                cobalt) + dynamicSource("u", "base source = u2"), "u"), [](double t) {
                    return EGS_Vector(10*t, 10*t, 0);
                });
            }
        },
        {
            "dynamic source, synchronize motion = yes", [&]() {
                EGS_BaseSource *s = create(timedSource("k1", "0.1 0.6") +
                                           dynamicSource("k", "base source = k1", "synchronize motion = yes\n"), "k");
                return hasTimes(s, {0.1, 0.6}) && same(app->next(s).x.x, 1) && same(app->next(s).x.x, 6);
            }
        },
        {
            "dynamic source, synchronized base source", [&]() {
                EGS_BaseSource *s = create(timedSource("v1", "0.1 0.6") +
                                           dynamicSource("v2", "base source = v1", "synchronize motion = yes\n") +
                                           dynamicSource("v", "base source = v2"), "v");
                return hasTimes(s, {0.1, 0.6}) && same(app->next(s).x.x, 2) && same(app->next(s).x.x, 12);
            }
        },
        {
            "dynamic source, synchronize motion = no", [&]() {
                // The time index of the base source is not used
                auto position = [](double t) {
                    return EGS_Vector(10*t, 0, 0);
                };
                return follows(create(timedSource("l1", "0.1") + dynamicSource("l", "base source = l1"), "l"), position) &&
                       follows(create(timedSource("m1", "0.1") + spreadSource("m2", "source name = m1") +
                                      dynamicSource("m", "base source = m2"), "m"), position);
            }
        },
        {
            "recycled particles of a phase-space file", [&]() {
                const string file = "source_time_index_phsp";
                writePhaseSpace(file, {0.125, 0.25, 0.5, 0.75});
                const string phsp = "iaea phase space file = " + file + "\nrecycle photons = 2\nrecycle electrons = 1";
                const vector<double> times = {0.125, 0.125, 0.125, 0.25, 0.25, 0.5, 0.5, 0.5, 0.75, 0.75};
                EGS_BaseSource *s = create(source("iaea_phsp_source", "n", phsp), "n");
                bool ok = s && contains(s);
                for (int i = 0; i < 10 && ok; i++) {
                    ok = same(app->next(s).time, times[i]);
                }
                remove((file + ".IAEAheader").c_str());
                remove((file + ".IAEAphsp").c_str());
                return ok;
            }
        },
        {
            "base source that does not exist", [&]() {
                return !create(dynamicSource("o", "base source = none", "synchronize motion = yes\n"), "o") &&
                !create(transformedSource("p", "source name = none"), "p");
            }
        },
        {
            "definition inside of a dynamic source", [&]() {
                return follows(create(dynamicSource("q", pointSource("q1", "0 0 2")), "q"), [](double t) {
                    return EGS_Vector(10*t, 0, 2);
                });
            }
        },
        {
            "definition inside of a transformed source", [&]() {
                EGS_BaseSource *s = create(transformedSource("r", pointSource("r1", "0 0 2")), "r");
                return s && same(app->next(s).x.z, 7);
            }
        },
        {
            "definition inside of an angular spread source", [&]() {
                EGS_BaseSource *s = create(spreadSource("s", pointSource("s1", "0 0 2")), "s");
                return s && same(app->next(s).x.z, 2);
            }
        },
        {
            "definitions inside of a source collection", [&]() {
                EGS_BaseSource *s = create(source("egs_source_collection", "t", pointSource("t1", "1 0 0") +
                                                  pointSource("t2", "2 0 0") + "weights = 1 3"), "t");
                double sum = 0;
                const int n = 10000;
                for (int i = 0; i < n && s; i++) {
                    sum += app->next(s).x.x;
                }
                return fabs(sum/n - 1.75) < 5*sqrt(0.25*0.75/n);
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
        printf("%-52s %s\n", cases[i].first.c_str(), ok ? "ok" : "FAILED");
        fflush(stdout);
    }
    printf("%d of %d cases passed\n", ncase - nfail, ncase);
    return nfail ? 1 : 0;
}
