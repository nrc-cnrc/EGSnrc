/*
###############################################################################
#
#  EGSnrc egs++ test: x-rays in ENSDF comments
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
 * With "atomic relaxations = ensdf", the x-rays of a radionuclide source are read
 * from the comments of the ENSDF file. An "XL (total)" line starts a group with
 * the lines that it is the sum of. Lines without an intensity get an equal share of
 * what the other lines in the group leave of the total. The test checks
 *
 *  - small files with a group in different places,
 *  - files in HEN_HOUSE/spectra/lnhb/ensdf, compared to a separate reading of the
 *    lines. Other nuclides than the default ones can be given as arguments.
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

static bool same(const vector<double> &a, const vector<double> &b, double tolerance = 1e-6) {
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

static const string header = "152SM T       {U Energy (keV)}   {U Intensity}  {U Line}                        \n",
                    blank = line("", "", ""),
                    parent = "152EU  P 0.0         3-                13.522 Y  16            1874.3    7      \n",
                    K = line("39.5229", "20.8", "XKA2") + line("40.1186", "37.7", "XKA1") + blank +
                        line("45.293", "", "XKB3", true) + line("45.413", "11.8", "XKB1", true) + blank,
                        auger = line("30.9-33.2", "", "KLL AUGER", true) + line("36.9-40.1", "5.0", "KLX AUGER", true) +
                                line("2.7-7.7", "70", "L AUGER");

// Reads comments with these lines and compares the intensities of x-rays and Auger electrons
static void check(const string &name, const string &lines, const vector<double> &xrays,
                  const vector<double> &augers = {}) {
    const string file = "ensdf_xrays_test_file.txt";
    ofstream(file) << header << lines << parent;
    EGS_Ensdf ensdf("Eu-152.txt", file, "ensdf", false, 0);
    remove(file.c_str());
    report(name, same(ensdf.getXRayIntensities(), xrays) && same(ensdf.getAugerIntensities(), augers));
}

struct Emissions {
    vector<double> energies, intensities;
};

// The mean of a range in keV. Some ranges are given on two lines, "8.9-" and "-12.92".
// As in the reader, these give 8.9 keV and half of 12.92 keV.
static double readEnergy(const string &s) {
    size_t minus = s.find('-');
    double a = atof(s.substr(0, minus).c_str());
    if (minus == string::npos || s.find_first_of("0123456789", minus) == string::npos) {
        return a;
    }
    return (a + atof(s.substr(minus + 1).c_str()))/2;
}

// Another way to read the x-rays or the Auger electrons of a file: collect the lines of
// a group, or of a record with bars, and then look at them together
static Emissions readFile(const string &file, bool xrays) {
    Emissions all, lines;
    double total = -1;      // of the current group
    bool bars = false;      // are the current lines a record with bars?
    auto finish = [&]() {
        size_t n = lines.energies.size();
        double sumE = 0, sum = 0;
        int numE = 0, given = 0;
        for (size_t i = 0; i < n; i++) {
            sumE += lines.energies[i];
            numE += lines.energies[i] > 0;
            sum += lines.intensities[i];
            given += lines.intensities[i] > 0;
        }
        if (bars && numE && given) {    // one entry with the mean values
            all.energies.push_back(sumE/numE);
            all.intensities.push_back(sum/given);
        }
        for (size_t i = 0; i < n && !bars; i++) {
            double intensity = lines.intensities[i];
            if (total >= 0 && intensity <= 0) {
                intensity = total - sum > 1e-10 ? (total - sum)/(n - given) : 0;
            }
            if (total >= 0 || intensity > 0) {
                all.energies.push_back(lines.energies[i]);
                all.intensities.push_back(intensity);
            }
        }
        lines = Emissions();
        total = -1;
    };
    ifstream data(file);
    string s;
    while (getline(data, s)) {
        string label = s.size() > 48 && s[6] == 'T' ? s.substr(47) : "";
        bool wanted = label.find(xrays ? "X" : "AUGER") != string::npos && (!xrays || label.find("AUGER") == string::npos),
             bar = wanted && s[30] == '|', first = label.find("(total)") != string::npos;
        if (!wanted || bar != bars || first) {
            finish();
        }
        bars = bar;
        if (first && wanted) {
            total = atof(s.substr(32, 10).c_str());
        }
        else if (wanted) {
            double energy = readEnergy(s.substr(13, 17));
            if (bar || energy > 0) {
                lines.energies.push_back(energy);
                lines.intensities.push_back(atof(s.substr(32, 10).c_str()));
            }
        }
    }
    finish();
    return all;
}

static vector<double> inKeV(vector<double> energies) {
    for (double &energy : energies) {
        energy *= 1000;
    }
    return energies;
}

int main(int argc, char **argv) {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    vector<string> nuclides(argv + 1, argv + argc);
    if (nuclides.empty()) {
        nuclides = {"Am-242m", "Cm-246", "Pa-234m", "Sm-151", "Co-60", "Cs-137", "Eu-152", "Ir-192", "I-125", "Sr-85", "Te-132", "Th-233"};
    }

    const vector<double> Kx = {20.8, 37.7, 11.8}, augers = {5, 70};
    auto with = [&](const vector<double> &L) {
        vector<double> all = Kx;
        all.insert(all.end(), L.begin(), L.end());
        return all;
    };
    const string total = line("4.99-7.68", "9", "XL (total)"),
                 given = line("4.99", "1", "XLL") + line("5.6-5.63", "5", "XLA") + line("6.2-7.2", "3", "XLB"),
                 missing = line("4.99", "", "XLL") + line("5.6-5.63", "5", "XLA") + line("6.2-7.2", "", "XLB"),
                 none = line("4.99", "", "XLL") + line("5.6-5.63", "", "XLA") + line("6.2-7.2", "", "XLB"),
                 tooMuch = line("4.99", "1", "XLL") + line("5.6-5.63", "9", "XLA") + line("6.2-7.2", "", "XLB"),
                 noTotal = line("4.99-7.68", "", "XL (total)"),
                 augerTotal = line("2.7-7.7", "8", "L AUGER (total)"),
                 augerNone = line("2.7-5", "", "LMM AUGER") + line("5-7.7", "", "LMX AUGER");

    check("no total line", K + given + blank + auger, with({1, 5, 3}), augers);
    check("group with all intensities", K + total + given + blank + auger, with({1, 5, 3}), augers);
    check("group with missing intensities", K + total + missing + blank + auger, with({2, 5, 2}), augers);
    check("group without any intensities", K + total + none + blank + auger, with({3, 3, 3}), augers);
    check("group with more than the total", K + total + tooMuch + blank + auger, with({1, 9, 0}), augers);
    check("group with a total without intensity", K + noTotal + none + blank + auger, with({0, 0, 0}), augers);
    check("group without a blank line after it", total + none + auger + K, {3, 3, 3, 20.8, 37.7, 11.8}, augers);
    check("group at the end of the comments", K + total + none, with({3, 3, 3}));
    check("group before other x-rays", total + none + blank + K + auger, {3, 3, 3, 20.8, 37.7, 11.8}, augers);
    check("two groups", total + none + total + given + blank + auger, {3, 3, 3, 1, 5, 3}, augers);
    check("group of Auger electrons", K + augerTotal + augerNone + blank + K, {20.8, 37.7, 11.8, 20.8, 37.7, 11.8}, {4, 4});
    check("group of Auger electrons without a blank line", augerTotal + augerNone + K + auger, Kx, {4, 4, 5, 70});

    for (const string &nuclide : nuclides) {
        string file = egsJoinPath(dir, nuclide + ".txt");
        EGS_Ensdf ensdf(nuclide + ".txt", file, "ensdf", false, 0);
        Emissions xrays = readFile(file, true), augers = readFile(file, false);
        report(nuclide, ifstream(file).is_open() &&
               same(inKeV(ensdf.getXRayEnergies()), xrays.energies, 2e-3) && same(ensdf.getXRayIntensities(), xrays.intensities) &&
               same(inKeV(ensdf.getAugerEnergies()), augers.energies, 2e-3) && same(ensdf.getAugerIntensities(), augers.intensities));
    }

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
