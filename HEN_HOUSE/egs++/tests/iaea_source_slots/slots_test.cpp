/*
###############################################################################
#
#  EGSnrc test: ids given to IAEA phase space sources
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

/*! \file slots_test.cpp
 *  \brief Check the ids that iaea_new_source gives to phase space sources.
 *
 * The IAEA phase space library keeps its open sources in arrays of
 * MAX_NUM_SOURCES slots, and the id of a source is the index of its slot.
 * This test checks that
 *
 *  - a source opened in the slot of a closed one gets the id of that slot,
 *    whatever the value of the id passed to iaea_new_source, and leaves the
 *    other open sources alone;
 *  - a source that fails to open does not use up a slot;
 *  - MAX_NUM_SOURCES sources can be open at once, and opening more of them
 *    fails with error -98 every time;
 *  - the routines report that a source does not exist, as documented, when
 *    it was closed or failed to open.
 *
 * Usage: slots_test [work directory]   (default: current directory)
 * Exit status 0 if every check passes.
 */

#include <cstdio>
#include <string>
#include <vector>

// after the standard headers: iaea_record.h defines the macros min and max
#include "iaea_phsp.h"
#include "iaea_record.h"

using namespace std;

static const IAEA_I32 READ = 1, WRITE = 2, APPEND = 3;

static string dir = ".";
static int n_failed = 0;

static void check(bool ok, const char *description) {
    printf("%s: %s\n", ok ? "  ok  " : "FAILED", description);
    fflush(stdout);
    if (!ok) {
        n_failed++;
    }
}

static string phspName(int i) {
    char buf[32];
    sprintf(buf, "/iaea_slots_test_%d", i);
    return dir + buf;
}

// the energy of the photons in phase space i, which tells the sources apart
static IAEA_Float energy(int i) {
    return (i + 1)*0.25f;
}

static void removeFiles(int i) {
    remove((phspName(i) + ".IAEAheader").c_str());
    remove((phspName(i) + ".IAEAphsp").c_str());
}

// open phase space i, passing id to the library as it is; returns the result
static IAEA_I32 openPhsp(int i, IAEA_I32 access, IAEA_I32 &id) {
    string name = phspName(i);
    vector<char> buf(name.begin(), name.end());
    buf.push_back('\0');
    IAEA_I32 result = 0;
    iaea_new_source(&id, &buf[0], &access, &result, (int)name.size());
    if (access == WRITE && result >= 0) {
        IAEA_I32 n_extra_float = 0, n_extra_int = 0;
        iaea_set_extra_numbers(&id, &n_extra_float, &n_extra_int);
        IAEA_I64 n_orig = 1;
        iaea_set_total_original_particles(&id, &n_orig);
    }
    return result;
}

static IAEA_I32 closePhsp(IAEA_I32 id) {
    IAEA_I32 result = 0;
    iaea_destroy_source(&id, &result);
    return result;
}

// write n photons of phase space i to the source with this id; returns the last
// n_stat, which is negative on failure
static IAEA_I32 writePhotons(IAEA_I32 id, int i_phsp, int n) {
    IAEA_I32 n_stat = 1;
    for (int i = 0; i < n && n_stat >= 0; ++i) {
        IAEA_I32 type = 1, extra_int = 0;
        IAEA_Float E = energy(i_phsp), wt = 1, x = 0, y = 0, z = 0, u = 0, v = 0, w = 1, extra_float = 0;
        n_stat = 1;
        iaea_write_particle(&id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_float, &extra_int);
    }
    return n_stat;
}

// read a photon and return its energy, or n_stat if that is negative
static IAEA_Float readPhoton(IAEA_I32 id) {
    IAEA_I32 n_stat = 0, type, extra_int = 0;
    IAEA_Float E = 0, wt, x, y, z, u, v, w, extra_float = 0;
    iaea_get_particle(&id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_float, &extra_int);
    return n_stat < 0 ? (IAEA_Float)n_stat : E;
}

static IAEA_I64 numParticles(IAEA_I32 id) {
    IAEA_I32 all = -1;
    IAEA_I64 n = 0;
    iaea_get_max_particles(&id, &all, &n);
    return n;
}

// does the file of phase space i have n photons, all of them its own?
static bool hasPhotons(int i, int n) {
    IAEA_I32 id = 0;
    if (openPhsp(i, READ, id) < 0) {
        return false;
    }
    bool ok = numParticles(id) == n;
    for (int j = 0; j < n; ++j) {
        ok = readPhoton(id) == energy(i) && ok;
    }
    closePhsp(id);
    return ok;
}

// do the routines report that there is no source with this id?
static bool reportedMissing(IAEA_I32 id) {
    IAEA_I32 result = 0, index = 0, n_float = 0, n_int = 0, one = 1;
    IAEA_I64 n_orig = 0, n_used = 0, record = 1;
    IAEA_Float emax = 0, constant = 0;
    bool ok = numParticles(id) < 0;
    iaea_get_maximum_energy(&id, &emax);
    ok = ok && emax < 0;
    iaea_get_extra_numbers(&id, &n_float, &n_int);
    ok = ok && n_float < 0 && n_int < 0;
    iaea_get_total_original_particles(&id, &n_orig);
    ok = ok && n_orig < 0;
    iaea_get_used_original_particles(&id, &n_used);
    ok = ok && n_used < 0;
    iaea_get_constant_variable(&id, &index, &constant, &result);
    ok = ok && result == -1;
    iaea_set_record(&id, &record, &result);
    ok = ok && result == -1;
    iaea_set_parallel(&id, &one, &one, &one, &result);
    ok = ok && result == -1;
    iaea_check_file_size_byte_order(&id, &result);
    ok = ok && result == -1;
    iaea_update_header(&id, &result);
    ok = ok && result < 0;
    return ok && readPhoton(id) == -1 && writePhotons(id, 0, 1) == -1 && closePhsp(id) < 0;
}

static void testReuse() {
    printf("\nReusing the slot of a closed source\n");
    IAEA_I32 a = 0, b = 0, c = 0;
    bool opened = openPhsp(0, WRITE, a) >= 0 && openPhsp(1, WRITE, b) >= 0 && openPhsp(2, WRITE, c) >= 0;
    check(opened && a != b && b != c && a != c, "three sources have different ids");
    writePhotons(a, 0, 10);
    writePhotons(b, 1, 20);
    writePhotons(c, 2, 30);
    check(closePhsp(b) >= 0, "the second one can be closed");

    // the id passed is that of a source that is open
    IAEA_I32 d = a;
    check(openPhsp(3, WRITE, d) >= 0, "another source can be opened");
    check(d != a && d != c, "it does not get the id of an open source");
    writePhotons(d, 3, 40);
    writePhotons(a, 0, 1);
    writePhotons(c, 2, 1);
    bool closed = closePhsp(d) >= 0;
    closed = closePhsp(a) >= 0 && closed;
    closed = closePhsp(c) >= 0 && closed;
    check(closed, "all of them can be closed");
    check(hasPhotons(0, 11) && hasPhotons(1, 20) && hasPhotons(2, 31) && hasPhotons(3, 40),
          "each file has the particles written to its source");
}

static void testFailures() {
    printf("\nSources that fail to open\n");

    // 1 has a header that is not one, 3 has no phase space file, 4 no files
    FILE *fp = fopen((phspName(1) + ".IAEAheader").c_str(), "w");
    if (fp) {
        fprintf(fp, "not a header\n");
        fclose(fp);
    }
    remove((phspName(3) + ".IAEAphsp").c_str());
    removeFiles(4);

    const IAEA_I32 access[2] = {READ, APPEND};
    bool failed = true, no_id = true, missing = true;
    for (int i = 0; i < MAX_NUM_SOURCES + 5; ++i) {
        const int which = i%3 == 0 ? 1 : i%3 == 1 ? 3 : 4;
        // an existing header is appended to with an empty phase space file
        // if that is missing, so phase space 3 is only opened for reading
        IAEA_I32 id = 0;
        failed = openPhsp(which, which == 3 ? READ : access[i%2], id) < 0 && failed;
        no_id = id == -1 && no_id;
        missing = missing && reportedMissing(id);
    }
    check(failed, "opening them fails");
    check(no_id, "their id is -1");
    check(missing, "the routines report that they do not exist");

    IAEA_I32 id = 0;
    check(openPhsp(0, READ, id) >= 0, "a source can still be opened after many failures");
    check(numParticles(id) == 11 && readPhoton(id) == energy(0), "and read");
    closePhsp(id);
}

static void testLimit() {
    printf("\nAs many sources as there are slots\n");
    vector<IAEA_I32> ids;
    vector<bool> used(MAX_NUM_SOURCES, false);
    bool distinct = true;
    for (int i = 0; i < MAX_NUM_SOURCES; ++i) {
        IAEA_I32 id = 0;
        if (openPhsp(0, READ, id) < 0) {
            break;
        }
        if (id < 0 || id >= MAX_NUM_SOURCES || used[id]) {
            distinct = false;
            break;
        }
        used[id] = true;
        ids.push_back(id);
    }
    printf("        (%d of %d opened)\n", (int)ids.size(), MAX_NUM_SOURCES);
    check(ids.size() == MAX_NUM_SOURCES && distinct, "all the slots can be used at once");

    bool refused = true;
    for (int i = 0; i < 2*MAX_NUM_SOURCES; ++i) {
        IAEA_I32 id = 0;
        refused = openPhsp(0, READ, id) == -98 && id == -1 && refused;
    }
    check(refused, "opening more of them fails with error -98 and id -1 every time");

    bool readable = true;
    for (size_t i = 0; i < ids.size(); ++i) {
        readable = readPhoton(ids[i]) == energy(0) && readable;
    }
    check(readable, "the open sources can still be read");

    if (!ids.empty()) {
        const size_t j = ids.size()/2;
        closePhsp(ids[j]);
        IAEA_I32 id = ids[0];
        check(openPhsp(2, READ, id) >= 0 && id == ids[j] && readPhoton(id) == energy(2) &&
              readPhoton(ids[0]) == energy(0), "closing one makes room for another");
    }
    for (size_t i = 0; i < ids.size(); ++i) {
        closePhsp(ids[i]);
    }
}

static void testClosed() {
    printf("\nSources that are closed\n");
    IAEA_I32 id = 0;
    check(openPhsp(0, READ, id) >= 0 && closePhsp(id) >= 0, "a source can be opened and closed");
    check(reportedMissing(id), "the routines then report that it does not exist");
    check(reportedMissing(-1) && reportedMissing(MAX_NUM_SOURCES),
          "as they do for ids out of range");
}

int main(int argc, char **argv) {
    if (argc > 1) {
        dir = argv[1];
    }
    testReuse();
    testFailures();
    testLimit();
    testClosed();
    for (int i = 0; i < 5; ++i) {
        removeFiles(i);
    }
    if (n_failed) {
        printf("\n%d checks FAILED\n", n_failed);
        return 1;
    }
    printf("\nAll checks passed\n");
    return 0;
}
