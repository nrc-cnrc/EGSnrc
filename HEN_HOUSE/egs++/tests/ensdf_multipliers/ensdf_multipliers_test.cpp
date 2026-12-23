/*
###############################################################################
#
#  EGSnrc egs++ test: multipliers of ENSDF intensities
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
 * In an ENSDF file, the intensities of a decay branch are multiplied by a
 * multiplier and by the branching ratio. If the intensities are already per 100
 * decays of the parent, the multiplier is the inverse of the branching ratio, but
 * rounded. EGS_Ensdf should then use the intensities as they are in the file.
 *
 * Checks the intensities with small files and with files in
 * HEN_HOUSE/spectra/lnhb/ensdf.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_ensdf.h"
#include "egs_functions.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

static int nfail = 0;

static void printNothing(const char *, ...) {}

static void check(const string &name, double value, double expected, double tolerance) {
    bool ok = fabs(value - expected) < tolerance;
    nfail += !ok;
    printf("%-58s %s, %.8g (expected %.8g)\n", name.c_str(), ok ? "ok" : "FAILED", value, expected);
    fflush(stdout);
}

// A beta decay (60 +- 1) and a gamma (50 +- 1), with these multipliers and branching ratio
static void checkMultipliers(const string &name, const string &gammaMultiplier, const string &branching,
                             const string &betaMultiplier, double gammaFactor, double betaFactor) {
    const string file = "ensdf_multipliers_test_file.txt";
    char normalization[100];
    snprintf(normalization, sizeof(normalization), "137BA  N %-10s%12s%-8s  %-8s%31s\n", gammaMultiplier.c_str(), "",
             branching.c_str(), betaMultiplier.c_str(), "");
    ofstream(file) << "137CS  P 0.0         7/2+              30.05 Y   8               1175.63   17   \n"
                   << normalization
                   << "137BA  L 0           3/2+               STABLE                                  \n"
                   << "137BA  L 661.657   3 11/2-             2.552 M   1                              \n"
                   << "137BA  B 513.97   17 60       1                                                 \n"
                   << "137BA  G 661.657   3 50       1                                                 \n";
    EGS_Ensdf ensdf("Cs-137.txt", file, "off", false, 0);
    remove(file.c_str());

    vector<BetaRecordLeaf *> betas = ensdf.getBetaRecords();
    vector<GammaRecord *> gammas = ensdf.getGammaRecords();
    bool found = betas.size() == 1 && gammas.size() == 1;
    check(name + ", beta", found ? betas[0]->getBetaIntensity() : -1, 60*betaFactor, 1e-9);
    check(name + ", gamma", found ? gammas[0]->getGammaIntensity() : -1, 50*gammaFactor, 1e-9);
}

static string nuclideFile(const string &nuclide) {
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    return egsJoinPath(dir, nuclide + ".txt");
}

int main() {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    // The inverse of 0.9985 is 1.0015023
    checkMultipliers("rounded multipliers", "1.002", "0.9985", "1.002", 1, 1);
    checkMultipliers("only the gamma multiplier is the inverse", "1.002", "0.9985", "1.0", 1, 0.9985);
    checkMultipliers("only the beta multiplier is the inverse", "0.5", "0.9985", "1.002", 0.5*0.9985, 1);

    // As for Pu-241 in the LNHB files. This could also mean intensities per 100
    // decays of the branch, but there is no way to tell the difference.
    checkMultipliers("multipliers rounded to 1", "1.0", "0.9995", "1.0", 1, 1);

    // Everything else is multiplied as before
    checkMultipliers("relative intensities", "0.5", "0.8", "1.1", 0.4, 0.88);
    checkMultipliers("intensities per 100 decays of the branch", "1.0", "0.8", "1.0", 0.8, 0.8);
    checkMultipliers("multipliers close to 1", "1.002", "1", "0.998", 1.002, 0.998);
    checkMultipliers("no multipliers", "", "0.9995", "", 0.9995, 0.9995);
    checkMultipliers("no multipliers or branching ratio", "", "", "", 1, 1);

    // The intensities in the files add up to 99.9978 for Pa-234m
    {
        EGS_Ensdf ensdf("Pa-234m.txt", nuclideFile("Pa-234m"), "off", false, 0);
        double sum = 0, strongest = 0;
        for (BetaRecordLeaf *beta : ensdf.getBetaRecords()) {
            sum += beta->getBetaIntensity();
            strongest = max(strongest, beta->getBetaIntensity());
        }
        for (GammaRecord *gamma : ensdf.getMetastableGammaRecords()) {
            sum += gamma->getTransitionIntensity();
        }
        check("Pa-234m, strongest beta decay", strongest, 97.599, 1e-9);
        check("Pa-234m, sum of all decays", sum, 99.9978, 0.0002);
    }

    // The alpha decays of Pu-241 are 0.00244% of all decays. They have to stay so
    // after the intensities are normalized, when they are cumulative.
    {
        EGS_Ensdf ensdf("Pu-241.txt", nuclideFile("Pu-241"), "off", false, 0);
        check("Pu-241, beta decay", ensdf.getBetaRecords().front()->getBetaIntensity(), 99.99756, 1e-9);
        ensdf.normalizeIntensities();
        double beta = ensdf.getBetaRecords().back()->getBetaIntensity(),
               alpha = ensdf.getAlphaRecords().back()->getAlphaIntensity() - beta;
        check("Pu-241, all alpha decays after normalization", 100*alpha, 0.00244, 0.00002);
    }

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
