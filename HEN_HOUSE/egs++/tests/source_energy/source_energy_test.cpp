/*
###############################################################################
#
#  EGSnrc egs++ test: energy deposited by the source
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
 * The radionuclide source deposits the energy of alpha particles where the decay
 * occurs. The test simulates decays of Po-210 with a base source that has other
 * weights than 1 and checks what an ausgab object scores for each of them:
 *
 *  - the region and the position of the decay, also if the source is transformed,
 *  - the statistical weight of the base source,
 *  - the energy, once and as part of the history of this decay,
 *  - the energy times the weight that scoreSourceEnergy() returns,
 *  - the energy, weight and region that getSourceEnergy() returns,
 *  - nothing for decays outside of the geometry and for particles of other sources.
 *
 * It does so for the default simulateSingleShower() and for applications that
 * re-implement it, also with several geometries like cavity or egs_chamber.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_ausgab_object.h"
#include "egs_base_geometry.h"
#include "egs_base_source.h"
#include "egs_functions.h"
#include "egs_input.h"
#include "egs_rndm.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

// A photon source, emits particles with 1 MeV. The alpha decays return no energy.
// Starts particles at x = 0.5, 1.5, 2.5, 3.5 cm in turn, with weights 2, 3, 4, 5
class WeightedSource : public EGS_BaseSource {
public:
    static int position;
    static int weight(int pos) {
        return pos + 2;
    }
    WeightedSource(EGS_Input *input = 0) : EGS_BaseSource(input) {
        otype = "WeightedSource";
    }
    EGS_Object *createObject(EGS_Input *input) {
        return new WeightedSource(input);
    }
    EGS_I64 getNextParticle(EGS_RandomGenerator *, int &q, int &latch, EGS_Float &E,
                            EGS_Float &wt, EGS_Vector &x, EGS_Vector &u) {
        position = (position + 1)%4;
        q = 0;
        latch = 0;
        E = 1;
        wt = weight(position);
        x = EGS_Vector(position + 0.5,0,0);
        u = EGS_Vector(-1,0,0);
        return ++n;
    }
    EGS_Float getEmax() const {
        return 1;
    }
    EGS_Float getFluence() const {
        return n;
    }
private:
    EGS_I64 n = 0;
};

int WeightedSource::position = -1;

// Keeps what is scored
class Recorder : public EGS_AusgabObject {
public:
    struct Event {
        int ireg, top_ireg;
        EGS_Float edep, wt, x;
        EGS_I64 ncase;
    };
    vector<Event> events;
    EGS_I64 current;
    Recorder() : EGS_AusgabObject("recorder"), current(-1) {}
    int processEvent(EGS_Application::AusgabCall iarg) {
        return processEvent(iarg, app->top_p.ir);
    }
    int processEvent(EGS_Application::AusgabCall, int ireg) {
        Event e = {ireg, app->top_p.ir, app->getEdep(), app->top_p.wt, app->top_p.x.x, current};
        events.push_back(e);
        return 0;
    }
    bool needsCall(EGS_Application::AusgabCall iarg) const {
        return iarg <= EGS_Application::ExtraEnergy;
    }
    void setCurrentCase(EGS_I64 ncase) {
        current = ncase;
    }
};

class TestApplication : public EGS_Application {
public:
    Recorder *recorder;

    // The default simulateSingleShower(), one that calls the source directly, or one
    // that simulates the particle at its position and 1 cm further, like the
    // applications with several calculation geometries
    enum Loop {Default, Direct, TwoPositions};
    Loop loop;
    EGS_Float returned; // sum of what scoreSourceEnergy() returns

    TestApplication(int argc, char **argv, EGS_BaseGeometry *g) : EGS_Application(argc,argv),
        recorder(new Recorder), loop(Default), returned(0), edep(0) {
        geometry = g;
        geometry->ref();
        rndm = EGS_RandomGenerator::defaultRNG();
        addAusgabObject(recorder);
    }
    void setSource(EGS_BaseSource *s) {
        source = s;
    }
    EGS_I64 currentCase() const {
        return current_case;
    }
    EGS_Float energy() const {
        return p.E;
    }
    // What an application with the default loop gets for its own results
    EGS_Float sourceEnergy(int &ireg, EGS_Float &wt) const {
        return getSourceEnergy(ireg, wt);
    }
    EGS_Float getEdep() {
        return edep;
    }
    void setEdep(EGS_Float e) {
        edep = e;
    }
    int ausgab(int) {
        return 0;
    }
    int simulateSingleShower() {
        // The last particle of the previous shower
        top_p.ir = 1;
        top_p.wt = 100;
        if (loop == Default) {
            return EGS_Application::simulateSingleShower();
        }
        EGS_Vector x, u;
        last_case = current_case;
        if (loop == Direct) {
            current_case = source->getNextParticle(rndm,p.q,p.latch,p.E,p.wt,x,u);
            return startNewShower();
        }
        current_case = getNextSourceParticle(x,u);
        int err = startNewShower();
        returned = 0;
        for (int i = 0; i < 2 && !err; i++) {
            p.x = x + EGS_Vector(i,0,0);
            p.u = u;
            returned += scoreSourceEnergy(geometry->isWhere(p.x),p.x);
        }
        return err;
    }
private:
    EGS_Float edep;
};

// Regions 0, 1, 2 are at x = 0..1, 1..2, 2..3 cm. The source is moved by the given distance.
static void check(const string &name, TestApplication &app, TestApplication::Loop loop, const string &source, int distance) {
    app.loop = loop;
    EGS_BaseSource *s = EGS_BaseSource::getSource(source);
    if (!s) {
        printf("%-52s FAILED, no source %s\n", name.c_str(), source.c_str());
        nfail++;
        return;
    }
    app.setSource(s);
    int bad = 0, scored = 0, decays = 0;
    string first;
    for (int i = 0; i < 3000 && decays < 1000; i++) {
        EGS_I64 last = app.currentCase();
        app.recorder->events.clear();
        app.simulateSingleShower();
        // 1 in 80000 decays emits a gamma after the alpha particle
        if (app.currentCase() == last) {
            continue;
        }
        vector<Recorder::Event> &e = app.recorder->events;
        int own_ireg = -1;
        EGS_Float own_wt = 0, own_edep = app.sourceEnergy(own_ireg, own_wt);
        // A particle of the photon source
        if (app.energy() > 0) {
            if ((e.size() || own_edep) && !bad++) {
                first = ", first: energy scored for a photon source";
            }
            continue;
        }
        decays++;
        int pos = WeightedSource::position, ireg = pos + distance;
        // one event for each position inside of the geometry
        size_t expected = 0;
        EGS_Float sum = 0;
        for (size_t j = 0; j < e.size(); j++) {
            sum += e[j].edep*e[j].wt;
        }
        bool ok = loop != TestApplication::TwoPositions || fabs(app.returned - sum) < 1e-6;
        for (int r = ireg; r <= ireg + (loop == TestApplication::TwoPositions) && r <= 2; r++) {
            size_t j = expected++;
            ok = ok && j < e.size() && e[j].ireg == r && e[j].top_ireg == r &&
                 e[j].wt == WeightedSource::weight(pos) &&
                 fabs(e[j].x - r - 0.5) < 1e-6 && e[j].edep > 4 && e[j].edep < 6 &&
                 // the energy is scored too early if the source is called directly
                 (loop == TestApplication::Direct || e[j].ncase == app.currentCase());
        }
        ok = ok && e.size() == expected;
        // getSourceEnergy() returns the last event, or 0 if nothing was scored
        ok = ok && (e.size() ? own_edep == e.back().edep && own_wt == e.back().wt && own_ireg == e.back().ireg : !own_edep);
        scored += e.size();
        if (!ok && !bad++) {
            char buf[200];
            snprintf(buf, sizeof(buf), ", first: %d event(s) for a decay in region %d with weight %d",
                     (int)e.size(), ireg > 2 ? -1 : ireg, WeightedSource::weight(pos));
            first = buf;
            if (e.size()) {
                snprintf(buf, sizeof(buf), ", got region %d, weight %g, %g MeV, history %lld of %lld",
                         e[0].top_ireg, e[0].wt, e[0].edep, (long long)e[0].ncase, (long long)app.currentCase());
                first += buf;
            }
        }
    }
    bool ok = !bad && decays == 1000;
    nfail += !ok;
    printf("%-52s %s, %d event(s) for %d decays, %d wrong%s\n", name.c_str(), ok ? "ok" : "FAILED", scored, decays, bad, first.c_str());
    fflush(stdout);
}

int main(int argc, char **argv) {
    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    string text =
        ":start geometry definition:\n"
        "  :start geometry:\n"
        "    library = egs_ndgeometry\n"
        "    type = EGS_XYZGeometry\n"
        "    name = box\n"
        "    x-planes = 0 1 2 3\n"
        "    y-planes = -1 1\n"
        "    z-planes = -1 1\n"
        "  :stop geometry:\n"
        "  simulation geometry = box\n"
        ":stop geometry definition:\n"
        ":start source definition:\n"
        "  :start source:\n"
        "    type = WeightedSource\n"
        "    name = base\n"
        "  :stop source:\n"
        "  :start source:\n"
        "    library = egs_radionuclide_source\n"
        "    name = decays\n"
        "    base source = base\n"
        "    :start spectrum:\n"
        "      type = radionuclide\n"
        "      nuclide = Po-210\n"
        "      alpha scoring = local\n"
        "    :stop spectrum:\n"
        "  :stop source:\n"
        "  :start source:\n"
        "    library = egs_transformed_source\n"
        "    name = moved\n"
        "    source name = decays\n"
        "    :start transformation:\n"
        "      translation = 1 0 0\n"
        "    :stop transformation:\n"
        "  :stop source:\n"
        "  :start source:\n"
        "    type = WeightedSource\n"
        "    name = photons\n"
        "  :stop source:\n"
        "  :start source:\n"
        "    library = egs_source_collection\n"
        "    name = mixture\n"
        "    source names = decays photons\n"
        "    weights = 1 1\n"
        "  :stop source:\n"
        "  simulation source = decays\n"
        ":stop source definition:\n";
    EGS_Input input;
    input.setContentFromString(text);
    EGS_BaseGeometry *geometry = EGS_BaseGeometry::createGeometry(&input);
    if (!geometry) {
        printf("FAILED: no geometry\n");
        return 1;
    }

    TestApplication app(argc, argv, geometry);
    EGS_Application::setActiveApplication(&app);
    EGS_BaseSource::addKnownSource(new WeightedSource);
    if (!EGS_BaseSource::createSource(&input)) {
        printf("FAILED: no source\n");
        return 1;
    }

    check("radionuclide source", app, TestApplication::Default, "decays", 0);
    check("transformed radionuclide source", app, TestApplication::Default, "moved", 1);
    check("mixture with a photon source", app, TestApplication::Default, "mixture", 0);
    check("application that calls the source directly", app, TestApplication::Direct, "decays", 0);
    check("application with two geometries", app, TestApplication::TwoPositions, "decays", 0);
    check("same, transformed radionuclide source", app, TestApplication::TwoPositions, "moved", 1);
    check("same, mixture with a photon source", app, TestApplication::TwoPositions, "mixture", 0);

    printf(nfail ? "%d case(s) failed\n" : "all cases passed\n", nfail);
    return nfail ? 1 : 0;
}
