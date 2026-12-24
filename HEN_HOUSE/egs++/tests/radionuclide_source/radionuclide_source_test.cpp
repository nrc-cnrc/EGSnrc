/*
###############################################################################
#
#  EGSnrc egs++ test: decays of the radionuclide source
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
 * Counts the decays and the photons of nuclides, alone and in mixtures. Cs-137
 * emits its photon with a half-life of 2.55 min after most of its decays.
 *
 *  - Mixtures have the given relative activities, whatever the order of the
 *    nuclides and the type of the atomic relaxations. All photons of a decay
 *    belong to the same history, and only these.
 *  - A source that continues from a stored state, or that combines the states
 *    of several sources, counts all decays.
 *  - Nothing is emitted after the experiment time, and photons that are emitted
 *    after it do not end the experiment.
 *  - The energy of alpha particles is deposited once per decay.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_base_geometry.h"
#include "egs_base_source.h"
#include "egs_functions.h"
#include "egs_input.h"
#include "egs_rndm.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

// The source needs an active application, which gets the energy of alpha particles
class TestApplication : public EGS_Application {
public:
    static double energy;
    TestApplication(int argc, char **argv, EGS_BaseGeometry *g) : EGS_Application(argc,argv) {
        geometry = g;
        geometry->ref();
    }
    int ausgab(int) {
        return 0;
    }
    void setEdep(EGS_Float edep) {
        energy += edep;
    }
    // Relaxation particles above 1 keV are emitted
    EGS_Float getEcut() {
        return 0.512;
    }
    EGS_Float getPcut() {
        return 0.001;
    }
    EGS_Float getRM() {
        return 0.511;
    }
};

double TestApplication::energy = 0;

// Starts all particles inside of the geometry and counts them
class CountingSource : public EGS_BaseSource {
public:
    CountingSource(EGS_Input *input = 0) : EGS_BaseSource(input), n(0) {
        otype = "CountingSource";
    }
    EGS_Object *createObject(EGS_Input *input) {
        return new CountingSource(input);
    }
    EGS_I64 getNextParticle(EGS_RandomGenerator *, int &q, int &latch, EGS_Float &E,
                            EGS_Float &wt, EGS_Vector &x, EGS_Vector &u) {
        q = 0;
        latch = 0;
        E = 1;
        wt = 1;
        n++;
        x = EGS_Vector(0,0,0);
        u = EGS_Vector(0,0,1);
        return n;
    }
    EGS_Float getEmax() const {
        return 1;
    }
    EGS_Float getFluence() const {
        return n;
    }
    bool storeState(ostream &data) const {
        bool ok = egsStoreI64(data,n);
        data << endl;
        return ok;
    }
    bool setState(istream &data) {
        return egsGetI64(data,n);
    }
    bool addState(istream &data) {
        EGS_I64 n_old = n;
        bool ok = setState(data);
        n += n_old;
        return ok;
    }
    void resetCounter() {
        n = 0;
    }
private:
    EGS_I64 n;
};

// Photons that identify a nuclide. Those of I-125 are its gamma and K x-rays
enum Photon { CO_1173, CO_1332, CS_662, LU_208, I_35, NPHOTONS };
static const double energies[NPHOTONS] = {1.1732, 1.3325, 0.6617, 0.2084, 0.031};
static const double widths[NPHOTONS] = {0.001, 0.001, 0.001, 0.001, 0.005};

// The number of decays, of those with each photon, with both photons of Co-60,
// and with photons of more than one nuclide
struct Counts {
    EGS_I64 decays, with[NPHOTONS], both, mixed;
};

class Test {
public:
    EGS_BaseSource *source;

    // nuclides is a list such as "Co-60 1 Cs-137 3", with the relative activities
    Test(const string &nuclides, const string &relaxations = "off", const string &options = "") : source(0) {
        static int n = 0;
        char id[20];
        snprintf(id, sizeof(id), "%d", ++n);
        string text = string(":start source definition:\n:start source:\ntype = CountingSource\nname = base") + id +
                      "\n:stop source:\n:start source:\nlibrary = egs_radionuclide_source\nname = decays" + id +
                      "\nbase source = base" + id + "\n" + options;
        istringstream list(nuclides);
        string nuclide, activity;
        while (list >> nuclide >> activity) {
            text += ":start spectrum:\ntype = radionuclide\nnuclide = " + nuclide + "\nrelative activity = " + activity +
                    "\natomic relaxations = " + relaxations + "\nalpha scoring = local\n:stop spectrum:\n";
        }
        text += string(":stop source:\nsimulation source = decays") + id + "\n:stop source definition:\n";
        EGS_Input input;
        input.setContentFromString(text);
        source = EGS_BaseSource::createSource(&input);
        if (!source) {
            printf("no source for %s\n", nuclides.c_str());
            exit(1);
        }
    }

    EGS_I64 next(int &q, EGS_Float &E, EGS_Float &wt, EGS_Vector &x) {
        static EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG();
        int latch;
        EGS_Vector u;
        return source->getNextParticle(rndm,q,latch,E,wt,x,u);
    }

    // Count n decays, but stop after ncall particles. The first particle of the
    // decay that follows is sampled to know that the last one is complete
    Counts run(EGS_I64 n, EGS_I64 ncall) {
        Counts c = Counts();
        bool has[NPHOTONS] = {false};
        EGS_I64 last = -1;
        for (EGS_I64 i = 0; i < ncall; i++) {
            int q;
            EGS_Float E, wt;
            EGS_Vector x;
            EGS_I64 ncase = next(q,E,wt,x);
            if (ncase != last) {
                for (int j = 0; j < NPHOTONS; j++) {
                    c.with[j] += has[j];
                }
                bool cobalt = has[CO_1173] || has[CO_1332];
                c.both += has[CO_1173] && has[CO_1332];
                c.mixed += cobalt + has[CS_662] + has[LU_208] + has[I_35] > 1;
                for (int j = 0; j < NPHOTONS; j++) {
                    has[j] = false;
                }
                if (c.decays == n) {
                    break;
                }
                c.decays++;
                last = ncase;
            }
            for (int j = 0; j < NPHOTONS; j++) {
                has[j] = has[j] || (wt > 0 && q == 0 && fabs(E - energies[j]) < widths[j]);
            }
        }
        return c;
    }
};

static void check(const string &name, double value, double expected, double tolerance) {
    bool ok = fabs(value - expected) <= tolerance;
    nfail += !ok;
    printf("%-70s %-6s %.4f, expected %.4f +- %.4f\n", name.c_str(), ok ? "ok" : "FAILED", value, expected, tolerance);
    fflush(stdout);
}

int main(int argc, char **argv) {
    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);
    EGS_Input input;
    string text = string(":start geometry definition:\n:start geometry:\nlibrary = egs_box\nname = box\nbox size = 1\n") +
                  ":stop geometry:\nsimulation geometry = box\n:stop geometry definition:\n";
    input.setContentFromString(text);
    EGS_BaseGeometry *geometry = EGS_BaseGeometry::createGeometry(&input);
    if (!geometry) {
        printf("no geometry\n");
        return 1;
    }
    TestApplication app(argc, argv, geometry);
    EGS_Application::setActiveApplication(&app);
    EGS_BaseSource::addKnownSource(new CountingSource);

    const EGS_I64 n = 40000;
    const EGS_I64 many = 1000*n;

    // Mixtures. The tolerances are about 4 standard deviations
    Counts co = Test("Co-60 1").run(n, many), cs = Test("Cs-137 1").run(n, many);
    double y_co = double(co.with[CO_1332])/n, y_both = double(co.both)/co.with[CO_1332], y_cs = double(cs.with[CS_662])/n;
    check("Co-60: decays with the 1.33 MeV photon", y_co, 0.9998, 0.001);
    check("Cs-137: decays with the 0.66 MeV photon", y_cs, 0.851, 0.01);
    const string mixtures[] = {"Co-60 1 Cs-137 3", "Cs-137 3 Co-60 1"};
    for (const string &mixture : mixtures) {
        Counts c = Test(mixture).run(n, many);
        check(mixture + ": fraction of Co-60 decays", c.with[CO_1332]/y_co/n, 0.25, 0.01);
        check(mixture + ": fraction of Cs-137 decays", c.with[CS_662]/y_cs/n, 0.75, 0.015);
        check(mixture + ": 1.33 MeV photons with a 1.17 MeV photon", double(c.both)/c.with[CO_1332], y_both, 0.003);
        check(mixture + ": decays with photons of both", c.mixed, 0, 0);
    }

    // Mixtures with atomic relaxations. With "ensdf", x-rays are not correlated
    // with decays, so they can be in the history of another nuclide
    for (const string &relaxations : {string("eadl"), string("ensdf")}) {
        double y_lu = double(Test("Lu-177 1", relaxations).run(n, many).with[LU_208])/n;
        double y_i = double(Test("I-125 1", relaxations).run(n, many).with[I_35])/n;
        for (const string &mixture : {string("I-125 1 Lu-177 1"), string("Lu-177 1 I-125 1")}) {
            Counts c = Test(mixture, relaxations).run(n, many);
            string name = mixture + ", " + relaxations + ": ";
            check(name + "fraction of Lu-177 decays", c.with[LU_208]/y_lu/n, 0.5, 0.055);
            if (relaxations == "eadl") {
                check(name + "fraction of I-125 decays", c.with[I_35]/y_i/n, 0.5, 0.015);
                check(name + "decays with photons of both", c.mixed, 0, 0);
            }
        }
    }

    // Stored states. The first particle of one more decay has been sampled
    for (const string &nuclides : {string("Co-60 1"), mixtures[0], mixtures[1]}) {
        Test first(nuclides), second(nuclides), sum(nuclides);
        stringstream state, state1, state2;
        first.run(300, many);
        first.source->storeState(state);
        first.source->storeState(state1);
        second.source->setState(state);
        check(nuclides + ": decays in the stored state", second.source->getFluence(), 301, 1e-6);
        second.run(200, many);
        check(nuclides + ": decays after a restart", second.source->getFluence(), 301 + 201, 1e-6);
        second.source->storeState(state2);
        sum.source->resetCounter();
        sum.source->addState(state1);
        sum.source->addState(state2);
        check(nuclides + ": decays of combined states", sum.source->getFluence(), 301 + 502, 1e-6);
    }

    // Experiment time: 100 decays/s in 300 s. The delayed photon of Cs-137 is
    // emitted in this time after a fraction 1 - (1 - exp(-a))/a of the decays
    double a = 300*log(2.)/153.12, f = 1 - (1 - exp(-a))/a;
    for (const string &nuclides : {string("Cs-137 1"), mixtures[0]}) {
        Test test(nuclides, "off", "activity = 100\nexperiment time = 300\n");
        Counts c = test.run(many, 200000);
        double f_cs = nuclides == mixtures[0] ? 0.75 : 1;
        check(nuclides + ", 300 s: decays", test.source->getFluence(), 30000, 700);
        check(nuclides + ", 300 s: Cs-137 decays with the photon", c.with[CS_662]/f_cs/c.decays, y_cs*f, 0.013);
        int nemitted = 0;
        for (int i = 0; i < 100; i++) {
            int q = -1;
            EGS_Float E = 1, wt = 1;
            EGS_Vector x(9,9,9);
            test.next(q,E,wt,x);
            nemitted += q != 0 || E != 0 || wt != 0 || x.x != 0;
        }
        check(nuclides + ", 300 s: particles after the experiment", nemitted, 0, 0);
    }
    Test none("Co-60 1 Cs-137 1", "off", "activity = 1\nexperiment time = 1e-30\n");
    none.run(100, 100);
    check("Co-60 1 Cs-137 1, 1e-30 s: decays", none.source->getFluence(), 0, 0);

    // Energy of alpha particles, with more than one spectrum to select from.
    // The short experiments end with either of them
    TestApplication::energy = 0;
    double decays = Test("Po-210 1 Po-210 1").run(n, many).decays + 1;
    check("Po-210, two spectra: MeV per decay", TestApplication::energy/decays, 5.3043, 0.001);
    TestApplication::energy = decays = 0;
    for (int i = 0; i < 10; i++) {
        Test test("Po-210 1 Po-210 1", "off", "activity = 1000\nexperiment time = 0.1\n");
        test.run(many, 1000);
        decays += test.source->getFluence();
    }
    check("Po-210, two spectra, 0.1 s: MeV per decay", TestApplication::energy/decays, 5.3043, 0.001);

    printf(nfail ? "%d check(s) failed\n" : "all checks passed\n", nfail);
    return nfail > 0;
}
