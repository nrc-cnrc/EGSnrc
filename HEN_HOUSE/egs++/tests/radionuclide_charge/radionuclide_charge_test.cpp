/*
###############################################################################
#
#  EGSnrc egs++ test: charge option of egs_radionuclide_source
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
 * The charge option of the radionuclide source selects which emissions it returns.
 * The source also deposits energy itself: that of alpha particles, and that of
 * fluorescent photons and Auger electrons below the transport cutoffs. The test
 * checks that this energy is only deposited if the charge of the emission is
 * allowed. The sum of the returned and the deposited energy per decay must
 * therefore not depend on the cutoffs, for photons and for electrons.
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
#include <string>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

// Adds up the energy that the source deposits
class TestApplication : public EGS_Application {
public:
    EGS_Float ecut, pcut; // kinetic energies in MeV
    EGS_Float deposited;

    TestApplication(int argc, char **argv, EGS_BaseGeometry *g) : EGS_Application(argc,argv),
        ecut(0.001), pcut(0.001), deposited(0) {
        geometry = g;
        geometry->ref();
        rndm = EGS_RandomGenerator::defaultRNG();
    }
    EGS_RandomGenerator *getRandom() {
        return rndm;
    }
    EGS_Float getRM() {
        return 0.511;
    }
    EGS_Float getEcut() {
        return ecut + getRM();
    }
    EGS_Float getPcut() {
        return pcut;
    }
    void setEdep(EGS_Float e) {
        deposited += e;
    }
    int ausgab(int) {
        return 0;
    }
};

// Energies per decay in keV
struct Energies {
    EGS_Float photons, soft_photons, electrons, deposited;
    EGS_Float sum() const {
        return photons + electrons + deposited;
    }
};

static string name(const string &nuclide, const string &charge) {
    return nuclide + " with " + charge;
}

// Cutoffs of the kinetic energy in keV
static Energies energiesPerDecay(TestApplication &app, const string &source, EGS_Float ecut, EGS_Float pcut) {
    Energies e = {0,0,0,0};
    EGS_BaseSource *s = EGS_BaseSource::getSource(source);
    if (!s) {
        printf("no source %s\n", source.c_str());
        nfail++;
        return e;
    }
    app.ecut = ecut/1000;
    app.pcut = pcut/1000;
    int q, latch;
    EGS_Float E, wt;
    EGS_Vector x, u;
    // Skip what belongs to the last decay of the previous case. The next decay starts
    // with the particle for which the number of decays changes
    EGS_I64 n = s->getNextParticle(app.getRandom(),q,latch,E,wt,x,u), last = n;
    const int ndecay = 40000;
    for (int decays = 0;;) {
        app.deposited = 0;
        n = s->getNextParticle(app.getRandom(),q,latch,E,wt,x,u);
        if (n != last && ++decays > ndecay) {
            break;
        }
        last = n;
        if (!decays) {
            continue;
        }
        E *= 1000;
        (q ? e.electrons : e.photons) += E;
        if (!q && E <= 10) {
            e.soft_photons += E;
        }
        e.deposited += 1000*app.deposited;
    }
    e.photons /= ndecay;
    e.soft_photons /= ndecay;
    e.electrons /= ndecay;
    e.deposited /= ndecay;
    return e;
}

static void check(const string &title, EGS_Float value, EGS_Float expected) {
    // The statistical uncertainty is below 2%
    bool ok = expected > 0 ? fabs(value/expected - 1) < 0.06 : value == 0;
    nfail += !ok;
    printf("%-50s %s, %.3f keV per decay, expected %.3f\n", title.c_str(), ok ? "ok" : "FAILED", value, expected);
    fflush(stdout);
}

static void checkRelaxations(TestApplication &app, const string &nuclide) {
    // With cutoffs of 1 keV, the source returns the photons and deposits electron energy
    Energies ref = energiesPerDecay(app, name(nuclide, "-1 0 1 2"), 1, 1);
    EGS_Float cutoffs[][2] = {{1,1}, {1,10}, {10,1}, {10,10}, {50,50}};
    for (size_t i = 0; i < sizeof(cutoffs)/sizeof(cutoffs[0]); i++) {
        EGS_Float ecut = cutoffs[i][0], pcut = cutoffs[i][1];
        char buf[100];
        snprintf(buf, sizeof(buf), "%s, cutoffs %g and %g keV, ", nuclide.c_str(), ecut, pcut);
        string title = buf;
        Energies all = energiesPerDecay(app, name(nuclide, "-1 0 1 2"), ecut, pcut);
        Energies photons = energiesPerDecay(app, name(nuclide, "0"), ecut, pcut);
        Energies electrons = energiesPerDecay(app, name(nuclide, "-1"), ecut, pcut);
        Energies none = energiesPerDecay(app, name(nuclide, "1 2"), ecut, pcut);
        check(title + "all charges", all.sum(), ref.sum());
        check(title + "photons", photons.sum(), ref.photons);
        check(title + "electrons", electrons.sum(), ref.electrons + ref.deposited);
        check(title + "other charges", none.sum(), 0);
        if (pcut == 10) {
            check(title + "deposited photons", photons.deposited, ref.soft_photons);
        }
    }
}

static string source(const string &nuclide, const string &charge) {
    return
        "  :start source:\n"
        "    library = egs_radionuclide_source\n"
        "    name = " + name(nuclide, charge) + "\n"
        "    base source = base\n"
        "    charge = " + charge + "\n"
        "    :start spectrum:\n"
        "      type = radionuclide\n"
        "      nuclide = " + nuclide + "\n"
        "      alpha scoring = local\n"
        "    :stop spectrum:\n"
        "  :stop source:\n";
}

int main(int argc, char **argv) {
    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    // Electron capture; electron capture and conversion electrons
    const string nuclides[] = {"Fe-55", "I-125"}, charges[] = {"-1 0 1 2", "0", "-1", "1 2"};
    // Alpha decay
    const string alphas[] = {"-1 0 1 2", "2", "0", "-1 0 1"};

    string text =
        ":start geometry definition:\n"
        "  :start geometry:\n"
        "    library = egs_box\n"
        "    name = box\n"
        "    box size = 2\n"
        "  :stop geometry:\n"
        "  simulation geometry = box\n"
        ":stop geometry definition:\n"
        ":start source definition:\n"
        "  :start source:\n"
        "    library = egs_point_source\n"
        "    name = base\n"
        "    position = 0 0 0\n"
        "    charge = 0\n"
        "    :start spectrum:\n"
        "      type = monoenergetic\n"
        "      energy = 1\n"
        "    :stop spectrum:\n"
        "  :stop source:\n";
    for (int i = 0; i < 4; i++) {
        text += source("Po-210", alphas[i]);
        for (int j = 0; j < 2; j++) {
            text += source(nuclides[j], charges[i]);
        }
    }
    text +=
        "  simulation source = base\n"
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
    if (!EGS_BaseSource::createSource(&input)) {
        printf("FAILED: no source\n");
        return 1;
    }

    for (int i = 0; i < 4; i++) {
        Energies e = energiesPerDecay(app, name("Po-210", alphas[i]), 1, 1);
        check("Po-210, charge = " + alphas[i], e.deposited, i < 2 ? 5304 : 0);
    }
    for (int j = 0; j < 2; j++) {
        checkRelaxations(app, nuclides[j]);
    }

    printf(nfail ? "%d case(s) failed\n" : "all cases passed\n", nfail);
    return nfail ? 1 : 0;
}
