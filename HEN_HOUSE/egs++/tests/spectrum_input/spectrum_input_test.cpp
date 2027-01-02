/*
###############################################################################
#
#  EGSnrc egs++ test: the spectrum input and the alias tables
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
 * Checks of EGS_BaseSpectrum::createSpectrum() and of the alias tables:
 *
 *  - valid spectra, in the input and in files, have the right average, maximum
 *    and sampled average,
 *  - invalid input gives no spectrum,
 *  - alias tables with zeros, unsorted energies, and copies of tables.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_alias_table.h"
#include "egs_base_source.h"
#include "egs_functions.h"
#include "egs_input.h"
#include "egs_rndm.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

static int nfail = 0;
static int nwarning = 0;
static EGS_RandomGenerator *rndm = 0;

static void printNothing(const char *, ...) {}
static void countWarning(const char *, ...) {
    nwarning++;
}

static void report(const string &name, double value, double expected, double tolerance) {
    bool ok = fabs(value - expected) <= tolerance;      // false for NaN
    nfail += !ok;
    printf("%-52s %9.5f, expected %9.5f +/- %-8.2g %s\n", name.c_str(), value, expected, tolerance,
           ok ? "ok" : "FAILED");
    fflush(stdout);
}

static EGS_BaseSpectrum *create(const string &content) {
    string text = ":start spectrum:\n" + content + "\n:stop spectrum:\n";
    EGS_Input input;
    input.setContentFromString(text);
    nwarning = 0;
    return EGS_BaseSpectrum::createSpectrum(&input);
}

// A valid spectrum. The sampled average must be within 5 standard deviations
static void valid(const string &name, const string &content, double average, double maximum,
                  int warnings = 0) {
    EGS_BaseSpectrum *s = create(content);
    if (!s) {
        report(name + ": no spectrum", 0, 1, 0);
        return;
    }
    report(name + ": average", s->expectedAverage(), average, 1e-5);
    report(name + ": maximum", s->maxEnergy(), maximum, 1e-5);
    report(name + ": warnings", nwarning, warnings, 0);
    const int n = 200000;
    double sum = 0, sum2 = 0, max = 0;
    for (int i = 0; i < n; i++) {
        double e = s->sampleEnergy(rndm);
        sum += e;
        sum2 += e*e;
        max = e > max ? e : max;
    }
    double sigma = sqrt(fabs(sum2/n - sum/n*sum/n)/n);
    report(name + ": sampled average", sum/n, average, 5*sigma + 1e-5);
    if (max > maximum*(1 + 1e-6)) {
        report(name + ": sampled maximum", max, maximum, 0);
    }
    delete s;
}

static void invalid(const string &name, const string &content) {
    EGS_BaseSpectrum *s = create(content);
    report(name + ": spectra created", s ? 1 : 0, 0, 0);
    if (!nwarning) {
        report(name + ": warnings", nwarning, 1, 0);
    }
    delete s;
}

static string table(const string &mode, const string &energies, const string &probabilities) {
    return "type = tabulated spectrum\nspectrum mode = " + mode + "\nenergies = " + energies +
           "\nprobabilities = " + probabilities;
}

static const char *file_name = "spectrum_input_test.spectrum";

static string file(const string &content) {
    ofstream out(file_name, ios::binary);
    out << content;
    return string("type = tabulated spectrum\nspectrum file = ") + file_name;
}

static void testAliasTables() {
    // interpolated, with two zeros in a row
    EGS_Float x[] = {1, 2, 3, 4, 5}, f[] = {0, 0, 1, 0, 0};
    EGS_AliasTable a(5, x, f, 2);
    report("table with zeros: average", a.getAverage(), 3, 1e-6);

    EGS_AliasTable copied(a), assigned;
    assigned = a;
    report("copy: average", copied.getAverage(), 3, 1e-6);
    report("copy: maximum", copied.getMaximum(), 5, 1e-6);
    report("assigned: average", assigned.getAverage(), 3, 1e-6);
    EGS_AliasTable emptied(a);
    emptied = EGS_AliasTable();
    report("assigned an empty table: average", emptied.getAverage(), 0, 0);
    bool same = true;
    for (int i = 0; i < 1000; i++) {
        EGS_RandomGenerator *r1 = rndm->getCopy(), *r2 = rndm->getCopy();
        EGS_Float v = a.sample(rndm);
        same = same && v == copied.sample(r1) && v == assigned.sample(r2);
        delete r1;
        delete r2;
    }
    report("copies: same energies", same, 1, 0);

    // the frequencies of discrete values, for both classes
    const int n = 7, ncase = 2000000;
    EGS_Float e[] = {3, 1, 7, 2, 6, 5, 4}, p[] = {0.1, 0, 0.3, 0.05, 0, 0.35, 0.2};
    EGS_AliasTable discrete(n, e, p, 0);
    EGS_SimpleAliasTable simple(n, p);
    report("discrete values: maximum", discrete.getMaximum(), 7, 0);
    vector<double> c1(n), c2(n);
    for (int i = 0; i < ncase; i++) {
        c1[discrete.sampleBin(rndm)] += 1./ncase;
        c2[simple.sample(rndm)] += 1./ncase;
    }
    for (int i = 0; i < n; i++) {
        double tolerance = 5*sqrt(p[i]*(1 - p[i])/ncase);
        string bin = "bin " + to_string(i);
        report("EGS_AliasTable, " + bin, c1[i], p[i], tolerance + 1e-9);
        report("EGS_SimpleAliasTable, " + bin, c2[i], p[i], tolerance + 1e-9);
    }

    // many bins, also the time
    const int large = 300000;
    vector<EGS_Float> lx(large), lf(large);
    double sum = 0, sum1 = 0;
    for (int i = 0; i < large; i++) {
        lx[i] = i;
        lf[i] = i%3 ? i%1000 : 0;
        sum += lf[i];
        sum1 += lf[i]*lx[i];
    }
    EGS_AliasTable many(large, &lx[0], &lf[0], 0);
    sum = sum1/sum;
    report("300000 values: average / expected", many.getAverage()/sum, 1, 1e-4);
    sum1 = 0;
    for (int i = 0; i < ncase; i++) {
        sum1 += many.sample(rndm)/ncase;
    }
    report("300000 values: sampled average / expected", sum1/sum, 1, 5*0.58/sqrt(1.*ncase));
}

int main() {
    egsSetInfoFunction(Information, printNothing);
    egsSetInfoFunction(Warning, countWarning);
    rndm = EGS_RandomGenerator::defaultRNG();

    valid("monoenergetic", "type = monoenergetic\nenergy = 1.25", 1.25, 1.25);
    invalid("monoenergetic, negative", "type = monoenergetic\nenergy = -1");

    valid("Gaussian", "type = Gaussian\nmean energy = 2\nsigma = 0.1", 2, 2.5);
    invalid("Gaussian, energy of 0", "type = Gaussian\nmean energy = 0\nsigma = 0.1");
    invalid("Gaussian, negative sigma", "type = Gaussian\nmean energy = 1\nsigma = -0.1");
    valid("double Gaussian", "type = Double Gaussian\nmean energy = 2\nsigma = 0.1 0.1", 2, 2.4);

    valid("uniform, range", "type = uniform\nrange = 1 2", 1.5, 2);
    valid("uniform, range in reverse order", "type = uniform\nrange = 2 1", 1.5, 2);
    valid("uniform, limits", "type = uniform\nminimum energy = 1\nmaximum energy = 2", 1.5, 2);
    invalid("uniform, no maximum", "type = uniform\nminimum energy = 1");
    invalid("uniform, one value", "type = uniform\nrange = 1");
    invalid("uniform, limits in reverse order", "type = uniform\nminimum energy = 2\nmaximum energy = 1");
    invalid("uniform, negative", "type = uniform\nrange = -1 1");

    valid("counts per bin", table("0", "0 1 3", "1 3"), 1.625, 3);
    valid("counts per MeV", table("1", "0 1 3", "1 1"), 1.5, 3);
    valid("lines", table("2", "1 2 3", "1 1 2"), 2.25, 3);
    valid("lines, not sorted", table("2", "3 1 2", "2 1 1"), 2.25, 3);
    valid("one line", table("2", "0.5", "3"), 0.5, 0.5);
    valid("interpolated", table("3", "0 1 2", "0 1 0"), 1, 2);
    valid("interpolated, zeros", table("3", "0 1 2 3 4", "0 0 1 0 0"), 2, 4);
    invalid("negative probability", table("2", "1 2 3", "1 -1 2"));
    invalid("probabilities of 0", table("2", "1 2 3", "0 0 0"));
    invalid("negative energy", table("2", "-1 2 3", "1 1 2"));
    invalid("energies not in order", table("1", "0 3 1", "1 1"));
    invalid("equal energies", table("0", "0 1 1", "1 1"));
    invalid("too few probabilities", table("2", "1 2 3", "1 1"));
    invalid("one energy, interpolated", table("3", "1", "1"));
    invalid("mode 4", table("4", "1 2", "1 1"));

    valid("file", file("title\n2, 0, 0\n1, 1\n3, 3\n"), 1.625, 3);
    valid("file, one line", file("title\n1, 0, 2\n0.5, 1\n"), 0.5, 0.5);
    valid("file, no newline at the end", file("title\n2 0 0\n1 1\n3 3"), 1.625, 3);
    valid("file, comments", file("title\n2, 0, 0  # a\n1, 1 ! b\n3, 3 c\nreference, 2020\n"), 1.625, 3);
    valid("file, CRLF", file("title\r\n2, 0, 0\r\n1, 1\r\n3, 3\r\n"), 1.625, 3);
    valid("file, several bins in a line", file("title\n2 0 0 1 1 3 3\n"), 1.625, 3);
    valid("file, more bins than given", file("title\n2, 0, 0\n1, 1\n3, 3\n4, 5\n"), 1.625, 3, 1);
    valid("file, comments without a space", file("title\n2, 0, 0# a\n1, 1! b\n3, 3#c\n"), 1.625, 3);
    invalid("file, Fortran exponents", file("title\n2, 0, 0\n1, 0.1D-2\n3, 0.3D-2\n"));
    invalid("file, text in a number", file("title\n2, 0, 0\n1, 1*2\n3, 3%\n"));
    invalid("file, fewer bins than given", file("title\n3, 0, 0\n1, 1\n3, 3\n"));
    invalid("file, energies not in order", file("title\n2, 0, 1\n3, 1\n1, 3\n"));
    invalid("file, negative probability", file("title\n2, 0, 1\n1, 1\n3, -3\n"));
    invalid("file, no bins", file("title\n0, 0, 1\n"));
    invalid("file, mode 4", file("title\n2, 0, 4\n1, 1\n3, 3\n"));
    invalid("file, empty", file(""));
    remove(file_name);
    invalid("file, missing", string("type = tabulated spectrum\nspectrum file = ") + file_name);

    testAliasTables();

    delete rndm;
    printf("%s\n", nfail ? "FAILED" : "All tests passed");
    return nfail ? 1 : 0;
}
