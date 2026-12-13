/*
###############################################################################
#
#  EGSnrc test: particle statistics read from an IAEA phase space header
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

/*! \file header_statistics_test.cpp
 *  \brief Check the maximum energy read from an IAEA phase space header.
 *
 * The header of an IAEA phase space has a block of statistics with one line
 * for each particle type present in the file. This test writes small phase
 * spaces with different sets of particle types, opens each one again for
 * reading and checks that iaea_get_maximum_energy returns the highest energy
 * written.
 *
 * The cases without photons, and the one with photons and positrons but no
 * electrons, fail if the lines of the block are given to the particle types
 * in order without regard to which types are present.
 *
 * Usage: header_statistics_test [work directory]   (default: current directory)
 * Exit status 0 if every case gives the maximum energy written.
 */

#include "iaea_phsp.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace std;

// IAEA particle types
static const IAEA_I32 PHOTON = 1, ELECTRON = 2, POSITRON = 3;

struct Case {
    const char *description;
    int n_types;
    IAEA_I32 types[3];
    IAEA_Float energies[3]; // the highest energy written for each type
};

// remove the phase space; returns false if a file is left behind
static bool removeFiles(const string &name) {
    bool ok = true;
    const char *ext[2] = {".IAEAphsp", ".IAEAheader"};
    for (int i = 0; i < 2; ++i) {
        string f = name + ext[i];
        FILE *fp = fopen(f.c_str(), "rb");
        if (fp) {
            fclose(fp);
            if (remove(f.c_str())) {
                ok = false;
            }
        }
    }
    return ok;
}

// write the phase space of a case and return the maximum energy read back
// from its header, or a negative number on failure
static IAEA_Float maximumEnergyReadBack(const Case &c, const string &name) {

    // iaea_new_source does not set the id when it reuses the slot of a source
    // that was destroyed. Every source of this test is destroyed before the
    // next one is created, so they all use the first slot.
    IAEA_I32 id = 0, result, access = 2;
    iaea_new_source(&id, (char *)name.c_str(), &access, &result, (int)name.size());
    if (result < 0) {
        fprintf(stderr, "Could not create the phase space %s (IAEA error %d)\n", name.c_str(), result);
        return -1;
    }
    IAEA_I32 n_extra_float = 0, n_extra_int = 0;
    iaea_set_extra_numbers(&id, &n_extra_float, &n_extra_int);

    // two particles of each type: one at half the highest energy, one at
    // the highest energy
    for (int t = 0; t < c.n_types; ++t) {
        for (int j = 1; j <= 2; ++j) {
            IAEA_I32 n_stat = 1, type = c.types[t], extra_int = 0;
            IAEA_Float E = c.energies[t]*j/2, wt = 1.f, extra_float = 0.f;
            IAEA_Float x = 0.f, y = 0.f, z = 0.f, u = 0.f, v = 0.f, w = 1.f;
            iaea_write_particle(&id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_float, &extra_int);
            if (n_stat < 0) {
                fprintf(stderr, "Could not write to the phase space %s\n", name.c_str());
                return -1;
            }
        }
    }
    iaea_destroy_source(&id, &result);

    access = 1;
    iaea_new_source(&id, (char *)name.c_str(), &access, &result, (int)name.size());
    if (result < 0) {
        fprintf(stderr, "Could not open the phase space %s (IAEA error %d)\n", name.c_str(), result);
        return -1;
    }
    IAEA_Float emax = -1;
    iaea_get_maximum_energy(&id, &emax);
    iaea_destroy_source(&id, &result);

    return emax;
}

int main(int argc, char **argv) {

    string dir = argc > 1 ? argv[1] : ".";
    string name = dir + "/iaea_header_statistics_test";

    const Case cases[] = {
        {"photons and electrons", 2, {PHOTON, ELECTRON}, {1.25f, 0.5f}},
        {"electrons only", 1, {ELECTRON}, {0.5f}},
        {"positrons only", 1, {POSITRON}, {0.75f}},
        {"electrons and positrons", 2, {ELECTRON, POSITRON}, {0.5f, 0.75f}},
        {"photons and positrons", 2, {PHOTON, POSITRON}, {0.25f, 0.75f}},
        {"photons, electrons and positrons", 3, {PHOTON, ELECTRON, POSITRON}, {0.25f, 0.5f, 0.75f}},
    };
    const int n_cases = sizeof(cases)/sizeof(cases[0]);

    int n_failed = 0;
    for (int i = 0; i < n_cases; ++i) {
        const Case &c = cases[i];

        IAEA_Float expected = 0;
        for (int t = 0; t < c.n_types; ++t) {
            if (c.energies[t] > expected) {
                expected = c.energies[t];
            }
        }

        IAEA_Float emax = maximumEnergyReadBack(c, name);
        bool ok = fabs(emax - expected) < 1e-4*expected;
        if (!removeFiles(name)) {
            fprintf(stderr, "Could not remove the phase space %s\n", name.c_str());
            ok = false;
        }
        if (!ok) {
            n_failed++;
        }

        printf("%-4s %-34s maximum energy written %g MeV, read back %g MeV\n",
               ok ? "PASS" : "FAIL", c.description, expected, emax);
    }

    printf("%d of %d cases passed\n", n_cases - n_failed, n_cases);

    return n_failed ? 1 : 0;
}
