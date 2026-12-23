/*
###############################################################################
#
#  EGSnrc egs++ test: columns of ENSDF comments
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
 * source are read from the comments of the ENSDF file. The energy has up to 15
 * characters, and the intensity up to 8, directly followed by its uncertainty:
 *
 *   207BI T        74.8157            0.00009815     XKA2
 *
 * is an intensity of 0.000098 with an uncertainty of 0.000015. The test checks that
 * no characters are lost, with
 *
 *  - small files with one line or record,
 *  - some lines of files in HEN_HOUSE/spectra/lnhb/ensdf.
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

static bool same(double a, double b) {
    return fabs(a - b) <= 1e-6*fabs(b);
}

// A comment line with the columns of the ENSDF files
static string line(const string &energy, const string &intensity, const string &uncertainty, const string &label,
                   bool bar = false) {
    char s[100];
    snprintf(s, sizeof(s), "152SM T        %-15s%s  %-8s%2s     %-31s\n", energy.c_str(), bar ? "|]" : "  ",
             intensity.c_str(), uncertainty.c_str(), label.c_str());
    return s;
}

// Reads comments that give one x-ray, and checks its energy (keV) and intensity
static void check(const string &name, const string &lines, double energy, double intensity) {
    const string file = "ensdf_columns_test_file.txt",
                 header = "152SM T       {U Energy (keV)}   {U Intensity}  {U Line}                        \n",
                 parent = "152EU  P 0.0         3-                13.522 Y  16            1874.3    7      \n";
    ofstream(file) << header << lines << line("", "", "", "") << parent;
    EGS_Ensdf ensdf("Eu-152.txt", file, "ensdf", false, 0);
    remove(file.c_str());
    vector<double> energies = ensdf.getXRayEnergies(), intensities = ensdf.getXRayIntensities();
    report(name, energies.size() == 1 && intensities.size() == 1 && same(1000*energies[0], energy) &&
           same(intensities[0], intensity));
}

// Checks that a file gives an x-ray or Auger line with this energy (keV) and intensity
static void checkNuclide(const string &nuclide, const string &label, bool auger, double energy, double intensity) {
    const char *hen_house = getenv("HEN_HOUSE");
    string dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house ? hen_house : ".", "spectra"), "lnhb"), "ensdf");
    EGS_Ensdf ensdf(nuclide + ".txt", egsJoinPath(dir, nuclide + ".txt"), "ensdf", false, 0);
    vector<double> energies = auger ? ensdf.getAugerEnergies() : ensdf.getXRayEnergies(),
                   intensities = auger ? ensdf.getAugerIntensities() : ensdf.getXRayIntensities();
    bool found = false;
    for (size_t i = 0; i < energies.size(); i++) {
        found = found || (same(1000*energies[i], energy) && same(intensities[i], intensity));
    }
    report(nuclide + " " + label, found);
}

int main() {

    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, printNothing);

    check("short energy and intensity", line("39.5229", "20.8", "3", "XKA2"), 39.5229, 20.8);
    check("intensity with 7 characters", line("39.5229", "0.00123", "45", "XKA2"), 39.5229, 0.00123);
    check("intensity with 8 characters", line("39.5229", "0.000017", "3", "XKA2"), 39.5229, 0.000017);
    check("intensity with 8 characters and 2 for uncertainty", line("39.5229", "0.000098", "15", "XKA2"), 39.5229, 0.000098);
    check("intensity with exponent", line("39.5229", "1.234E-5", "15", "XKA2"), 39.5229, 1.234e-5);
    check("energy with 15 characters", line("11.1177-19.5043", "37", "4", "XL"), (11.1177 + 19.5043)/2, 37);
    check("record with bars", line("111.891-116.467", "", "", "XKB3", true) + line("117.876", "0.000226", "8", "XKB1", true),
          ((111.891 + 116.467)/2 + 117.876)/2, 0.000226);

    // The values are from the files. The energy is the mean of a range and of the lines of a record.
    checkNuclide("At-211", "XKA2", false, 74.8157, 0.000098);
    checkNuclide("At-211", "XKB2 to XKO23", false, (89.732 + 90.074 + 90.421)/3, 0.000017);
    checkNuclide("Pr-144m", "XKB2 to XKO23", false, (43.335 + 43.451 + 43.548)/3, 0.000017);
    checkNuclide("Po-215", "XLL", false, 9.186, 0.000016);
    checkNuclide("Po-215", "XLB", false, (12.1443 + 13.3763)/2, 0.00032);
    checkNuclide("Am-241", "K AUGER", true, (73.5 + 83.13 + 90.36 + 97.28 + 107.1 + 114.58)/6, 0.000114);

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
