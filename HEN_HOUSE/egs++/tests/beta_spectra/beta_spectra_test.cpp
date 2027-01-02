/*
###############################################################################
#
#  EGSnrc egs++ test: beta spectra of radionuclides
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
 * EGS_RadionuclideBetaSpectrum calculates the energy spectra of beta particles from
 * the endpoint energies in the files of HEN_HOUSE/spectra/lnhb/ensdf. The test checks
 *
 *  - the mean energies of some transitions against those of LNHB, from the EAV
 *    records of the same files,
 *  - that the sampled energies have the mean of the spectrum, and are not above
 *    the endpoint,
 *  - that the spectrum has no step at the energy of the screening correction.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_functions.h"
#include "egs_radionuclide_source.h"
#include "egs_rndm.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

static void report(const string &name, double value, double expected, double tolerance) {
    bool ok = fabs(value - expected) <= tolerance;      // false for NaN
    nfail += !ok;
    printf("%-46s %9.3f, expected %9.3f +/- %-8.3g %s\n", name.c_str(), value, expected, tolerance,
           ok ? "ok" : "FAILED");
    fflush(stdout);
}

// The spectra need an active application, which gives the rest mass of the electron
class TestApplication : public EGS_Application {
public:
    TestApplication(int argc, char **argv) : EGS_Application(argc,argv) {}
    int ausgab(int) {
        return 0;
    }
    EGS_Float getRM() {
        return 0.5109989461;
    }
};

struct Transition {
    const char *nuclide;
    int charge;
    double endpoint;    // in keV
    double mean;        // in keV, EAV of the file
    double tolerance;   // in % of the mean
};

static const Transition transitions[] = {
    // allowed
    {"H-3", -1, 18.564, 5.68, 1}, {"Ni-63", -1, 66.98, 17.434, 1}, {"Ru-106", -1, 39.4, 10.03, 1},
    {"Sm-151", -1, 76.4, 19.7, 1}, {"Pu-241", -1, 20.8, 5.8, 15}, {"Ac-227", -1, 6.9, 1.7, 3},
    {"Pb-210", -1, 17, 4.3, 3}, {"P-32", -1, 1710.66, 695.5, 1}, {"Rh-106", -1, 3546, 1511.1, 1},
    // non-unique forbidden
    {"Pb-210", -1, 63.5, 16.3, 2}, {"Tc-99", -1, 293.8, 94.6, 8}, {"Lu-177", -1, 385.4, 111.7, 1},
    // unique forbidden
    {"Sr-90", -1, 545.9, 195.7, 2}, {"Y-90", -1, 2278.7, 926.7, 2}, {"Cs-137", -1, 513.97, 174.32, 2},
    // the daughter has the Z of the special cases Tl-204 and Bi-210
    {"Tl-208", -1, 1801.3, 649.5, 2}, {"Tl-208", -1, 1290.5, 441.5, 2},
    {"Bi-212", -1, 2252.1, 834.2, 2}, {"Bi-213", -1, 1423, 492.2, 2}, {"Bi-213", -1, 983, 320.4, 2},
    // the special cases, with measured shapes. The 1175 keV transition of Cs-137 is not
    // here: the mean energy of LNHB (416 keV) is that of an allowed shape, and the measured
    // shape used by the code gives 273 keV
    {"Tl-204", -1, 763.7, 243.9, 4}, {"Bi-210", -1, 1161.2, 317, 4}, {"Cl-36", -1, 709.53, 316, 4},
    // positrons
    {"F-18", 1, 633.9, 249.5, 1}, {"Na-22", 1, 546.45, 215.62, 1}, {"Ga-68", 1, 1899.1, 836, 1}
};

static void test(const Transition &t, EGS_RandomGenerator *rndm) {
    string name = string(t.nuclide) + " ";
    char energy[40];
    snprintf(energy, sizeof(energy), "%g keV", t.endpoint);
    name += energy;

    string file = string(getenv("HEN_HOUSE")) + "/spectra/lnhb/ensdf/" + t.nuclide + ".txt";
    EGS_Ensdf ensdf(t.nuclide, file, "eadl", false, 0);
    EGS_RadionuclideBetaSpectrum spectra(&ensdf, "no");
    for (BetaRecordLeaf *beta : ensdf.getBetaRecords()) {
        double endpoint = beta->getFinalEnergy()*1000;
        if (beta->getCharge() != t.charge || fabs(endpoint - t.endpoint) > 0.5) {
            continue;
        }
        const EGS_AliasTable *table = beta->getSpectrum();
        double mean = table->getAverage()*1000;
        report(name + ": mean", mean, t.mean, t.mean*t.tolerance/100);

        // Sample, and count the energies in a tenth of the screening energy below
        // and above it
        const int n = 1000000;
        double V = 1.13*pow(beta->getZ(), 1.333)/pow(137.036, 2)*510.9989461;
        double sum = 0, max = 0, below = 0, above = 0;
        for (int i = 0; i < n; i++) {
            double e = table->sample(rndm)*1000;
            sum += e;
            max = e > max ? e : max;
            below += e > 0.9*V && e <= V;
            above += e > V && e < 1.1*V;
        }
        report(name + ": mean of the sampled energies", sum/n, mean, 0.003*mean);
        report(name + ": highest sampled energy", max, endpoint, 0.05*endpoint);
        if (max > endpoint*(1 + 1e-9)) {
            report(name + ": energy above the endpoint", max, endpoint, 0);
        }
        // The expected difference is a few percent. Skipped if it cannot be seen
        if (t.charge == -1 && below + above > 2000 && V < 0.5*endpoint) {
            report(name + ": below / above screening energy", below/above, 1, 0.25);
        }
        return;
    }
    report(name + ": transition not found", 0, 1, 0);
}

int main(int argc, char **argv) {
    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);
    if (!getenv("HEN_HOUSE")) {
        printf("HEN_HOUSE is not set\n");
        return 1;
    }
    TestApplication app(argc, argv);
    EGS_Application::setActiveApplication(&app);
    EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG();
    for (const Transition &t : transitions) {
        test(t, rndm);
    }
    delete rndm;
    printf("%s\n", nfail ? "FAILED" : "All tests passed");
    return nfail ? 1 : 0;
}
