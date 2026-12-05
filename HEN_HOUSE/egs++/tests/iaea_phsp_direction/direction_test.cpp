/*
###############################################################################
#
#  EGSnrc egs++ test: directions delivered by iaea_phsp_source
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

/*! \file direction_test.cpp
 *  \brief Check that iaea_phsp_source delivers unit direction vectors.
 *
 * Writes a small IAEA phase space with random directions (stored, as always, in
 * single precision), reads it back through iaea_phsp_source and reports the
 * largest deviation of |u| from 1, for the directions as stored and as delivered.
 * egs++ geometries assume unit directions; a direction off unit length by ~1e-7
 * makes intersection distances wrong by the same fraction, which causes geometry
 * errors where surfaces of different geometries coincide.
 *
 * The last record written has a direction that is not a number. It must be
 * delivered with zero weight and a unit direction.
 *
 * Usage: direction_test [work directory]   (default: current directory)
 * Exit status 0 if every particle written is delivered once, with its energy
 * and weight, and | |u| - 1 | is within a few times the precision of EGS_Float.
 */

#include "egs_base_source.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_rndm.h"
#include "egs_vector.h"
#include "iaea_phsp.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <random>
#include <string>

using namespace std;

static const double pi = 3.14159265358979323846;

static string phsp_name;
static int n_rewind_warnings = 0, n_direction_warnings = 0;

// remove the phase space; returns false if a file is left behind
static bool removeFiles() {
    bool ok = true;
    const char *ext[2] = {".IAEAphsp", ".IAEAheader"};
    for (int i = 0; i < 2; ++i) {
        string f = phsp_name + ext[i];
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

static void fail(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    removeFiles();
    exit(1);
}

static void onWarning(const char *fmt, ...) {
    if (strstr(fmt, "reached the end")) {
        n_rewind_warnings++;
    }
    if (strstr(fmt, "invalid direction")) {
        n_direction_warnings++;
    }
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

int main(int argc, char **argv) {

    string dir = argc > 1 ? argv[1] : ".";
    phsp_name = dir + "/iaea_direction_test";
    const string &name = phsp_name;
    const IAEA_I32 nparticles = 100000;
    const IAEA_Float energy = 0.03f;

    // write the phase space
    IAEA_I32 id, result, access = 2;
    iaea_new_source(&id, (char *)name.c_str(), &access, &result, (int)name.size());
    if (result < 0) {
        fail("Could not create the phase space %s (IAEA error %d)\n", name.c_str(), result);
    }
    IAEA_I32 n_extra_float = 0, n_extra_int = 0;
    iaea_set_extra_numbers(&id, &n_extra_float, &n_extra_int);

    // Uniform numbers in [0,1) built from the generator output directly, so
    // that the same phase space is written with every standard library.
    mt19937_64 rng(1);
    struct Uniform {
        double operator()(mt19937_64 &r) const {
            return (r() >> 11) * (1.0/9007199254740992.0);
        }
    } uni;
    double max_stored = 0;
    for (IAEA_I32 i = 0; i <= nparticles; ++i) {
        double cost = 2*uni(rng) - 1, sint = sqrt(1 - cost*cost), phi = 2*pi*uni(rng);
        IAEA_I32 n_stat = 1, type = 1, extra_int = 0;
        IAEA_Float E = energy, wt = 1.f, extra_float = 0.f;
        IAEA_Float x = (IAEA_Float)(0.4*uni(rng) - 0.2), y = (IAEA_Float)(0.4*uni(rng) - 0.2),
                   z = (IAEA_Float)(0.4*uni(rng) - 0.2);
        IAEA_Float u = (IAEA_Float)(sint*cos(phi)), v = (IAEA_Float)(sint*sin(phi)), w = (IAEA_Float)cost;
        if (i == nparticles) {
            // the last record: a direction that is not a number
            u = numeric_limits<IAEA_Float>::quiet_NaN();
        }
        else {
            double dev = fabs(sqrt((double)u*u + (double)v*v + (double)w*w) - 1);
            if (dev > max_stored) {
                max_stored = dev;
            }
        }
        iaea_write_particle(&id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_float, &extra_int);
    }
    IAEA_I64 n_orig = nparticles + 1;
    iaea_set_total_original_particles(&id, &n_orig);
    iaea_destroy_source(&id, &result);
    if (result < 0) {
        fail("Could not close the phase space %s (IAEA error %d)\n", name.c_str(), result);
    }

    // read it back through iaea_phsp_source
    string spec = ":start source definition:\n"
                  "    :start source:\n"
                  "        library = iaea_phsp_source\n"
                  "        name = phsp\n"
                  "        iaea phase space file = " + name + "\n"
                  "        particle type = all\n"
                  "    :stop source:\n"
                  "    simulation source = phsp\n"
                  ":stop source definition:\n";
    EGS_Input input;
    input.setContentFromString(spec);
    EGS_BaseSource *src = EGS_BaseSource::createSource(&input);
    if (!src) {
        fail("Could not create the iaea_phsp_source.\n");
    }
    egsSetInfoFunction(Warning, onWarning);
    EGS_RandomGenerator *r = EGS_RandomGenerator::defaultRNG();
    double max_delivered = 0;
    long long n_wrong = 0;
    EGS_I64 ncase = 0;
    for (IAEA_I32 i = 0; i < nparticles; ++i) {
        int q, latch;
        EGS_Float E, wt;
        EGS_Vector x, u;
        ncase = src->getNextParticle(r, q, latch, E, wt, x, u);
        double dev = fabs(sqrt(u.length2()) - 1);
        if (!(dev <= max_delivered)) {
            max_delivered = dev;
        }
        // every record written is a photon of the same energy and unit weight
        if (q != 0 || fabs(E - energy) > 1e-6*energy || wt != 1) {
            n_wrong++;
        }
    }
    bool count_ok = ncase == nparticles && n_rewind_warnings == 0;

    // the record without a direction
    int q, latch;
    EGS_Float E, wt;
    EGS_Vector x, u;
    src->getNextParticle(r, q, latch, E, wt, x, u);
    bool bad_ok = wt == 0 && fabs(sqrt(u.length2()) - 1) < 1e-12 && n_direction_warnings == 1;

    // the source keeps the phase space open: delete it before removing the files
    delete src;
    bool removed = removeFiles();

    double tol = 8*numeric_limits<EGS_Float>::epsilon();
    bool ok = max_delivered < tol && n_wrong == 0 && count_ok && bad_ok;
    printf("%s: %d particles; largest | |u| - 1 |: as stored %.3g, as delivered %.3g (limit %.3g)\n",
           ok ? "PASS" : "FAIL", nparticles, max_stored, max_delivered, tol);
    printf("    records with a wrong charge, energy or weight: %lld; histories counted: %lld; "
           "rewinds: %d\n", n_wrong, (long long)ncase, n_rewind_warnings);
    printf("    record with an invalid direction: weight %g, |u| = %.17g, warnings: %d\n",
           (double)wt, sqrt(u.length2()), n_direction_warnings);
    if (!removed) {
        printf("    note: could not remove %s.IAEAphsp / .IAEAheader\n", name.c_str());
    }
    return ok ? 0 : 1;
}
