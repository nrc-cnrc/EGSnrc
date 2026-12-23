/*
###############################################################################
#
#  EGSnrc egs++ test: energy ranges in ENSDF comments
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
 * With "atomic relaxations = ensdf", the x-rays and Auger electrons of a radionuclide
 * source are read from the comments of the ENSDF file. A range of energies can be split
 * over two lines, which share the total intensity:
 *
 *   137BA T        3.954-5.809        0.90     5     XL (total)
 *   137BA T        3.954                             XLL
 *   137BA T         -5.809                           XLG
 *
 * Both lines must have the energy in the middle of the range, here 4.8815 keV. If only
 * one end of a range is given, that is the energy. The test checks this with
 *
 *  - small files with a few lines,
 *  - all files in HEN_HOUSE/spectra/lnhb/ensdf that have an energy with only an upper end.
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

static void report(const string &name, bool ok, const vector<double> &energies) {
    nfail += !ok;
    printf("%-52s %s", name.c_str(), ok ? "ok" : "FAILED, energies (keV):");
    for (size_t i = 0; !ok && i < energies.size(); i++) {
        printf(" %g", 1000*energies[i]);
    }
    printf("\n");
    fflush(stdout);
}

static bool same(double a, double b) {
    return fabs(a - b) <= 1e-6*fabs(b);
}

// A comment line with the columns of the ENSDF files
static string line(const string &energy, const string &intensity, const string &label, bool bar = false) {
    char s[100];
    snprintf(s, sizeof(s), "152SM T        %-15s%s  %-8s       %-31s\n", energy.c_str(), bar ? "|]" : "  ",
             intensity.c_str(), label.c_str());
    return s;
}

// Reads the comments, and checks all energies (keV) of the x-rays or Auger electrons
static void check(const string &name, const string &lines, const vector<double> &expected, bool auger = false) {
    const string file = "ensdf_split_ranges_test_file.txt",
                 header = "152SM T       {U Energy (keV)}   {U Intensity}  {U Line}                        \n",
                 parent = "152EU  P 0.0         3-                13.522 Y  16            1874.3    7      \n";
    ofstream(file) << header << lines << line("", "", "") << parent;
    EGS_Ensdf ensdf("Eu-152.txt", file, "ensdf", false, 0);
    remove(file.c_str());
    vector<double> energies = auger ? ensdf.getAugerEnergies() : ensdf.getXRayEnergies();
    bool ok = energies.size() == expected.size();
    for (size_t i = 0; ok && i < energies.size(); i++) {
        ok = same(1000*energies[i], expected[i]);
    }
    report(name, ok, energies);
}

// Checks how many x-rays or Auger lines of a nuclide have this energy (keV)
static void checkNuclide(const string &nuclide, const string &label, double energy, int number, bool auger = false) {
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    EGS_Ensdf ensdf(nuclide + ".txt", egsJoinPath(dir, nuclide + ".txt"), "ensdf", false, 0);
    vector<double> energies = auger ? ensdf.getAugerEnergies() : ensdf.getXRayEnergies();
    int found = 0;
    for (size_t i = 0; i < energies.size(); i++) {
        found += same(1000*energies[i], energy);
    }
    report(nuclide + " " + label, found == number, energies);
}

int main() {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    const string total = line("4-8", "10", "XL (total)");
    check("range on one line", total + line("4-8", "", "XLA"), {6});
    check("range over two lines, 4- and -8", total + line("4-", "", "XLA") + line(" -8", "", "XLG"), {6, 6});
    check("range over two lines, 4 and -8", total + line("4", "", "XLL") + line(" -8", "", "XLG"), {6, 6});
    check("range over two lines, 4-5 and -8", total + line("4-5", "", "XLA") + line(" -8", "", "XLG"), {6, 6});
    check("another line before the range", total + line("4", "", "XLL") + line("5-", "", "XLA") + line(" -8", "", "XLG"), {4, 6.5, 6.5});
    check("another line after the range", total + line("4", "", "XLL") + line(" -7", "", "XLB") + line("8", "", "XLG"), {5.5, 5.5, 8});
    check("range of Auger electrons over two lines", line("4-8", "10", "L AUGER (total)") + line("4", "", "LMM AUGER") +
          line(" -8", "", "LXY AUGER"), {6, 6}, true);
    check("range over two lines of a record", line("4-", "", "XKB1", true) + line(" -8", "10", "XKB3", true), {6});
    check("only a lower end", line("4-", "10", "XLA"), {4});
    check("only an upper end", line(" -8", "10", "XLG"), {8});
    check("upper end after a line with an intensity", total + line("4", "9", "XLL") + line(" -8", "1", "XLG"), {4, 8});
    check("upper end after a line without an energy", total + line("4", "", "XLL") + line(" -", "", "XLA") + line(" -8", "", "XLG"), {4, 8});
    check("range over two lines without a total intensity", line("4-", "", "XLA") + line(" -8", "", "XLG"), {});
    check("upper end of an Auger line after an x-ray", line("3", "10", "XKA1") + total + line("4", "", "XLL") +
          line(" -8", "", "LXY AUGER"), {3, 4});

    // Ranges over two lines
    struct {
        const char *nuclide, *label;
        double lower, upper;
    } ranges[] = {
        {"Ar-37", "XLL, XLB", 0.1833, 0.2681}, {"At-217", "XLL, XLG", 9.421, 15.708}, {"Ba-137m", "XLL, XLG", 3.954, 5.809},
        {"Co-56", "XLL, XLB", 0.615, 0.792}, {"Co-60", "XLL, XLG", 0.74, 0.94}, {"Cs-137", "XLL, XLG", 3.954, 5.809},
        {"Eu-152", "XLA, XLG (Sm)", 5.61, 7.18}, {"Eu-154", "XLL, XLG (Sm)", 4.99, 7.49}, {"Ga-66", "XLL, XLB", 0.884, 1.035},
        {"I-129", "XLL, XLG", 3.6, 5.4}, {"Ir-192", "XLA, XLG (Os)", 8.9, 12.92}, {"Ir-192", "XLA, XLG (Pt)", 9.4, 13.8},
        {"Ir-194", "XLL, XLG", 8.268, 13.361}, {"Nb-95", "XLL, XLG", 2.01, 2.83}, {"Nb-95m", "XLL, XLG (Nb)", 1.9, 2.66},
        {"Ni-57", "XLL, XLG", 0.678, 0.87}, {"Re-188", "XLL, XLG", 7.82, 12.92}, {"Sc-44", "XLL, XLG", 0.35, 0.412},
        {"Ti-44", "XLL, XLG", 0.348, 0.468}, {"Tm-170", "XLL, XLG (Er)", 6.15, 9.43}
    };
    for (const auto &r : ranges) {
        checkNuclide(r.nuclide, r.label, (r.lower + r.upper)/2, 2);
    }

    // Lines with their own intensity and only an upper end
    checkNuclide("F-18", "L AUGER", 0.0143, 1, true);
    checkNuclide("Sr-85", "XLG", 2.05, 1);
    checkNuclide("Tl-204", "XLG (Hg)", 14.847, 1);

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
