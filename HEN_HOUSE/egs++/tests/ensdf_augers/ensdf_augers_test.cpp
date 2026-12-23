/*
###############################################################################
#
#  EGSnrc egs++ test: Auger electrons in ENSDF comments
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
 * With "atomic relaxations = ensdf", the Auger electrons of a radionuclide source
 * are read from the comments of the ENSDF file. Lines with a bar form one record,
 * with one intensity for all of them. The test checks that such a record is not
 * lost if it is at the end of the comments, with
 *
 *  - small files with a record in different places,
 *  - the files in HEN_HOUSE/spectra/lnhb/ensdf that end with such a record and
 *    give an intensity for it.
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

static void report(const string &name, bool ok) {
    nfail += !ok;
    printf("%-52s %s\n", name.c_str(), ok ? "ok" : "FAILED");
    fflush(stdout);
}

static void printNothing(const char *, ...) {}

static bool same(const vector<double> &a, const vector<double> &b, double tolerance) {
    bool ok = a.size() == b.size();
    for (size_t i = 0; i < a.size() && ok; i++) {
        ok = fabs(a[i] - b[i]) <= 1e-9 + tolerance*fabs(b[i]);
    }
    return ok;
}

// A comment line with the columns of the ENSDF files
static string line(const string &energy, const string &intensity, const string &label, bool bar = false) {
    char s[100];
    snprintf(s, sizeof(s), "152SM T        %-15s%s  %-15s%-31s\n", energy.c_str(), bar ? "|]" : "  ",
             intensity.c_str(), label.c_str());
    return s;
}

static const string header =
    "152SM T       {U Energy (keV)}   {U Intensity}  {U Line}                        \n";

// Reads a file and compares, to 1%, the Auger electrons (energies in keV) and the intensities of x-rays
static void check(const string &name, const string &file, const vector<double> &energies,
                  const vector<double> &intensities, const vector<double> *xrays = 0) {
    EGS_Ensdf ensdf("Eu-152.txt", file, "ensdf", false, 0);
    vector<double> e = ensdf.getAugerEnergies();
    for (double &energy : e) {
        energy *= 1000;     // from MeV
    }
    report(name, ifstream(file).is_open() && same(e, energies, 0.01) && same(ensdf.getAugerIntensities(), intensities, 0.01) &&
           (!xrays || same(ensdf.getXRayIntensities(), *xrays, 0.01)));
}

static void checkLines(const string &name, const string &lines, const vector<double> &energies,
                       const vector<double> &intensities, const vector<double> &xrays) {
    const string file = "ensdf_augers_test_file.txt";
    ofstream(file) << header << lines;
    check(name, file, energies, intensities, &xrays);
    remove(file.c_str());
}

int main() {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    const string parent = "152EU  P 0.0         3-                13.522 Y  16            1874.3    7      \n",
                 level = "152SM  L 0           0+                                                         \n",
                 blank = line("", "", ""),
                 L = line("2-4", "70", "L AUGER"),
                 K = line("30-32", "", "KLL AUGER", true) + line("36-40", "5", "KLX AUGER", true) +
                     line("42-46", "", "KXY AUGER", true),
                     noIntensity = line("30-32", "", "KLL AUGER", true) + line("36-40", "", "KLX AUGER", true),
                     xray = line("45.293", "", "XKB3", true) + line("45.413", "12", "XKB1", true);
    const double Kmean = (31 + 38 + 44)/3.;

    checkLines("record before other lines", K + L + parent, {Kmean, 3}, {5, 70}, {});
    checkLines("record before a blank line", L + K + blank + parent, {3, Kmean}, {70, 5}, {});
    checkLines("record at the end", L + K + parent, {3, Kmean}, {70, 5}, {});
    checkLines("only this record", K + parent, {Kmean}, {5}, {});
    checkLines("record at the end without intensity", L + noIntensity + parent, {3}, {70}, {});
    checkLines("x-ray record at the end", L + xray + parent, {3}, {70}, {12});
    checkLines("records at the end of two blocks of comments", K + parent + level + header + K + level,
    {Kmean, Kmean}, {5, 5}, {});

    // The values are from the files. The energy is the mean of the lines of the record.
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    auto mean = [](const vector<double> &limits) {
        double sum = 0;
        for (double limit : limits) {
            sum += limit;
        }
        return sum/limits.size();
    };
    check("Cl-36", egsJoinPath(dir, "Cl-36.txt"), {
        mean({1.98, 2.12, 2.22, 2.3, 2.44, 2.46}), mean({2.511, 2.669, 2.831, 2.942, 3.149, 3.174})
    }, {1.58, 0.13});
    check("Ir-194", egsJoinPath(dir, "Ir-194.txt"), {mean({50.4, 55.02, 61.12, 64.62, 71.7, 74.1})}, {0.035});
    check("Na-22", egsJoinPath(dir, "Na-22.txt"), {mean({0.75, 0.81})}, {8.8});
    check("Na-24", egsJoinPath(dir, "Na-24.txt"), {mean({1.102, 1.182, 1.214, 1.252, 1.301, 1.301})}, {0.001148});
    check("Re-188", egsJoinPath(dir, "Re-188.txt"), {mean({47.71, 51.89, 57.79, 60.47, 67.68, 69.95})}, {0.21});
    check("Tm-170", egsJoinPath(dir, "Tm-170.txt"), {
        mean({37.79, 40.56, 45.47, 49.1, 53.02, 57.43}), mean({40.16, 43.23, 48.36, 52.36, 56.48, 61.29})
    }, {0.0072, 0.182});

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
