/*
###############################################################################
#
#  EGSnrc egs++ test: decays of metastable nuclides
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
 * A metastable level can decay by more than one gamma transition. Their intensities
 * do not add up to exactly 100%, so EGS_Ensdf::normalizeIntensities() adjusts them.
 * The test follows the decay scheme after this, level by level, and checks
 *
 *  - that the probabilities of all events add up to 1. If they do not, the
 *    radionuclide source takes the rest as fission events without any particles,
 *  - the number of gammas per 100 decays,
 *
 * with small files and with files in HEN_HOUSE/spectra/lnhb/ensdf.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_ensdf.h"
#include "egs_functions.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

struct Gamma {
    double energy;     // keV
    double intensity;  // per 100 decays
    double tolerance;
};

// Checks the decays of a file. The probabilities of the decays, and of the
// transitions from a level, are cumulative after normalizeIntensities().
static void check(const string &name, const string &nuclide, const string &file, const vector<Gamma> &expected) {
    EGS_Ensdf ensdf(nuclide + ".txt", file, "off", false, 0);
    ensdf.normalizeIntensities();

    map<LevelRecord *, double> reached;
    double sum = 0;
    vector<BetaRecordLeaf *> betas = ensdf.getBetaRecords();
    for (size_t i = 0; i < betas.size(); i++) {
        reached[betas[i]->getLevelRecord()] += betas[i]->getBetaIntensity() - sum;
        sum = betas[i]->getBetaIntensity();
    }
    vector<AlphaRecord *> alphas = ensdf.getAlphaRecords();
    for (size_t i = 0; i < alphas.size(); i++) {
        reached[alphas[i]->getLevelRecord()] += alphas[i]->getAlphaIntensity() - sum;
        sum = alphas[i]->getAlphaIntensity();
    }
    vector<GammaRecord *> metastable = ensdf.getMetastableGammaRecords();
    for (size_t i = 0; i < metastable.size(); i++) {
        reached[metastable[i]->getLevelRecord()] += metastable[i]->getTransitionIntensity() - sum;
        sum = metastable[i]->getTransitionIntensity();
    }

    // Gammas from unknown levels are separate events in the source
    vector<GammaRecord *> uncorrelated = ensdf.getUncorrelatedGammaRecords();
    double total = uncorrelated.size() ? uncorrelated.back()->getTransitionIntensity() : sum;

    // From the highest level down
    vector<LevelRecord *> levels = ensdf.getLevelRecords();
    stable_sort(levels.begin(), levels.end(), [](LevelRecord *a, LevelRecord *b) {
        return a->getEnergy() > b->getEnergy();
    });
    vector<GammaRecord *> gammas = ensdf.getGammaRecords();
    vector<double> emitted(gammas.size());
    for (size_t l = 0; l < levels.size(); l++) {
        double last = 0;
        for (size_t i = 0; i < gammas.size(); i++) {
            if (gammas[i]->getLevelRecord() == levels[l]) {
                double transitions = reached[levels[l]] * (gammas[i]->getTransitionIntensity() - last);
                last = gammas[i]->getTransitionIntensity();
                emitted[i] = 100 * transitions * gammas[i]->getGammaIntensity() / sum;
                reached[gammas[i]->getFinalLevel()] += transitions;
            }
        }
    }

    bool ok = metastable.size() > 0 && fabs(total - 1) < 1e-9;
    string values;
    for (size_t e = 0; e < expected.size(); e++) {
        double value = -1;
        for (size_t i = 0; i < gammas.size(); i++) {
            if (fabs(1000*gammas[i]->getDecayEnergy() - expected[e].energy) < 1e-3) {
                value = emitted[i];
            }
        }
        ok = ok && fabs(value - expected[e].intensity) < expected[e].tolerance;
        char s[100];
        snprintf(s, sizeof(s), ", %g keV: %.8g", expected[e].energy, value);
        values += s;
    }
    nfail += !ok;
    printf("%-46s %s, sum: %.9f%s\n", name.c_str(), ok ? "ok" : "FAILED", total, values.c_str());
    fflush(stdout);
}

// Records with the columns of the ENSDF files. The uncertainty is in units of the last digit.
static string gamma(const string &energy, const string &intensity, const string &uncertainty,
                    const string &conversion = "", const string &conversionUncertainty = "") {
    char s[100];
    snprintf(s, sizeof(s), "137BA  G %-10s  %-8s%2s%24s%-7s%2s%16s\n", energy.c_str(), intensity.c_str(),
             uncertainty.c_str(), "", conversion.c_str(), conversionUncertainty.c_str(), "");
    return s;
}

static string beta(const string &energy, const string &intensity, const string &uncertainty) {
    char s[100];
    snprintf(s, sizeof(s), "137LA  B %-10s  %-8s%2s%49s\n", energy.c_str(), intensity.c_str(), uncertainty.c_str(), "");
    return s;
}

// A file with the given level and gamma records of a metastable nuclide
static void checkRecords(const string &name, const string &records, const vector<Gamma> &expected,
                         const string &betaBranch = "") {
    const string file = "ensdf_metastable_test_file.txt",
                 parent = "137BA  P 661.657   3 11/2-             2.5545 M  13                             \n",
                 normalization = "137BA  N 1.0         1.0       1                                                \n",
                 ground = "137BA  L 0           3/2+               STABLE                                  \n";
    ofstream(file) << betaBranch << parent << normalization << ground << records;
    check(name, "Ba-137m", file, expected);
    remove(file.c_str());
}

static void checkNuclide(const string &nuclide, const vector<Gamma> &expected = {}) {
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    check(nuclide, nuclide, egsJoinPath(dir, nuclide + ".txt"), expected);
}

int main() {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    const string
    middle = "137BA  L 283.46    7 1/2+                                                       \n",
    top    = "137BA  L 661.657   3 11/2-             2.552 M   1                              \n",
    weak   = gamma("378.20", "1.0E-5", "9");

    checkRecords("one gamma, less than 100%", top + gamma("661.655", "99.5", "1"), {{661.655, 100, 1e-6}});
    checkRecords("one gamma, more than 100%", top + gamma("661.655", "100.5", "1"), {{661.655, 100, 1e-6}});
    checkRecords("two gammas, first one weak, less than 100%", middle + top + weak + gamma("661.655", "99.5", "1"),
    {{661.655, 100, 1e-4}});
    checkRecords("two gammas, first one weak, more than 100%", middle + top + weak + gamma("661.655", "100.5", "1"),
    {{661.655, 100, 1e-4}});
    checkRecords("two gammas, last one weak", middle + top + gamma("661.655", "100.5", "1") + weak, {{661.655, 100, 1e-4}});
    // 90 and 12 per 102 decays. All decays by the 378 keV gamma also give the 283 keV one.
    checkRecords("two strong gammas and a level between", middle + gamma("283.46", "90", "1") + top +
                 gamma("378.20", "90", "1") + gamma("661.655", "12", "1"), {
        {378.20, 100*90/102., 1e-6}, {661.655, 100*12/102., 1e-6}, {283.46, 100*90/102., 1e-6}
    });

    // The missing 1% is shared by the beta decays and the metastable level in proportion to
    // their uncertainties, 2 and 1 + 3
    const string betaBranch = "137BA  P 661.657   3 11/2-             2.5545 M  13                             \n"
                              "137LA  N 1.0         1.0       1                                                \n"
                              "137LA  L 0           7/2+               STABLE                                  \n" +
                              beta("1000", "59", "2");
    checkRecords("beta decays and two gammas", middle + top + gamma("378.20", "10", "1") + gamma("661.655", "30", "3"), {
        {378.20, 10*(1 + 4/6./40), 1e-6}, {661.655, 30*(1 + 4/6./40), 1e-6}
    }, betaBranch);
    // 10 +- 1 gammas with a conversion coefficient of 3.0 are 40 +- 4 decays
    checkRecords("beta decays and a gamma with conversion", top + gamma("661.655", "10", "1", "3.0", "3"),
    {{661.655, 10*(1 + 4/6./40), 1e-6}}, betaBranch);

    // The intensities are from the files, and the tolerances are about their uncertainties
    checkNuclide("Tc-99m", {{140.511, 88.5, 0.2}, {142.683, 0.023, 0.002}});
    checkNuclide("Y-90m", {{202.53, 97.1, 1.4}, {479.51, 90.97, 0.24}, {682.04, 0.322, 0.022}});
    checkNuclide("Ba-137m", {{283.46, 1.91e-5, 2e-6}, {378.20, 1.06e-5, 9e-7}, {661.6553, 89.90, 0.14}});
    checkNuclide("Te-123m", {{88.46, 0.0909, 0.0027}, {158.97, 83.99, 0.1}});

    // One gamma from the metastable level, some with other decays
    checkNuclide("Nb-93m");
    checkNuclide("Nb-95m", {{204.117, 2.28, 0.1}, {235.69, 25.1, 0.3}});
    checkNuclide("Xe-131m");
    checkNuclide("Pa-234m");
    checkNuclide("Ag-110m", {{116.48, 0.0080, 0.0003}});

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
