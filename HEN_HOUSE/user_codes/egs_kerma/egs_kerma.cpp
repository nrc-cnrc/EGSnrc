/*
###############################################################################
#
#  EGSnrc egs++ egs_kerma application
#  Copyright (C) 2016 National Research Council Canada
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
#
#  Author:        Ernesto Mainegra-Hing, 2016
#
#  Contributors:
#
###############################################################################
#
#   C++ user code for estimating the quantity kerma in a scoring volume. Kerma in
#   each scoring volume region, as well as total and differential photon fluence
#   can be requested in the scoring options input block.
#
#   Two calculation options are available:
#
#  - If a forced-detection (FD) geometry provided, a ray-tracing towards and across
#    the FD geometry combined with an exponential track-length (eTL) scoring technique
#    is used to score kerma and fluence for photons reaching the scoring volume
#    if they haven't been in any of the exclusion regions. Photons interacting inside
#    the scoring regions are included.
#
#  - If no geometry provided, a linear track-length (TL) scoring 'a la FLURZnrc' is
#    used.
#
#  Required: E*muen or E*mutr file for scoring either collision or total kerma
#  --------  for the scoring medium (unique).
#
#  Calculations for multiple geometries
#
#  Kerma ratios can be calculated using a correlated scoring technique
#
#  Exclusion of user specified regions
#
#  Scoring volume regions must be provided (perhaps use labels?)
#
#  Dose calculation in the scoring volume can be done using a dose scoring AO.
#  This could be useful to check the validity of the kerma-approximation.
#
#  NOTE 1 : Dose calculation with very high ECUT produces an estimate of
            total kerma, not collision kerma.
#  NOTE 2 : dose scoring ONLY makes sense for ONE calculation geometry.
#           If more than one geometry defined, dose scoring should NOT
#           be used as it would score dose for all geometries in one
#           scoring array.
#
###############################################################################
*/

#include <cstdlib>
#include <climits>
// We derive from EGS_AdvancedApplication => need the header file.
#include "egs_advanced_application.h"
// We use scoring objects provided by egspp => need the header file.
#include "egs_scoring.h"
// Every C++ EGSnrc application needs this header file
#include "egs_interface2.h"
// We use egsInformation() => need the egs_functions.h header file.
#include "egs_functions.h"
// We use the EGS_Input class
#include "egs_input.h"
// To get the maximum source energy
#include "egs_base_source.h"
// The random number generator
#include "egs_rndm.h"
// Transformations
#include "egs_transformations.h"
// Interpolators
#include "egs_interpolator.h"

#include <fstream>
#include <iostream>

#define calculatePhotonMFP F77_OBJ_(calculate_photon_mfp,CALCULATE_PHOTON_MFP)
extern __extc__ void calculatePhotonMFP(EGS_Float *,EGS_Float *);
#define doRayleigh F77_OBJ_(do_rayleigh,DO_RAYLEIGH)
extern __extc__ void doRayleigh();
#define calculatePhotonBranching F77_OBJ_(calculate_photon_branching,CALCULATE_PHOTON_BRANCHING)
extern __extc__ void calculatePhotonBranching(EGS_Float *gbr1,EGS_Float *gbr2);
extern __extc__ void F77_OBJ(pair,PAIR)();
extern __extc__ void F77_OBJ(compt,COMPT)();
extern __extc__ void F77_OBJ(photo,PHOTO)();

#define TSTEP_MAX 1e35


//const EGS_Float kermaEpsilon = 1.0/(1ULL<<50);
const EGS_Float kermaEpsilon = 4.0*2.225E-308;// About 4 times the Min. normal positive double

/* Output option for total or primary kerma */
enum OutputKind {total, primary};

/* Output option for total or primary kerma */
enum OutputKind {total, primary};

class APP_EXPORT EGS_KermaApplication : public EGS_AdvancedApplication {

public:

    /*! Constructor */
    EGS_KermaApplication(int argc, char **argv) :
        EGS_AdvancedApplication(argc,argv), ngeom(0),
        kerma(0), kerma_r(0), kerma_p(0), scg(0), scg_kp(0),
        fd_geom(0), ncg(0), flug(0),flugT(0), verbose(false),
        score_primaries(false), is_scatter_correction(true),
        imp_active(false),
        m_primary(0.0), m_tot(0.0),
        prev_ir_imp(-1),
        n_split_events(0), n_cap_events(0), max_stack_needed(0),
        score_int_flu(false) {
        Eph_ave = 0.0;
        Nph = 0.0;
        Eph_sc  = 0.0;
        Eph_sc_p = 0.0;
        Eph_sc_p = 0.0;
        Nsc = 0.0;
        Nsc_p = 0.0;
        Nsc_p = 0.0;
        Eel_ave = 0.0, Nel = 0.0;
    };

    /*! Destructor.  */
    ~EGS_KermaApplication() {
        if (ngeom > 0) {


            if (kerma_r) {
                for (int j=0; j<ngeom; j++) if (kerma_r[j]) {
                       delete kerma_r[j];
                }
                       delete kerma_r[j];
                }
                if (kerma_r) {
                    delete [] kerma_r;
                }
            }

            if (kerma_p) {
                for (int j=0; j<ngeom; j++) if (kerma_p[j]) {
                        delete kerma_p[j];
                }
                if (kerma_p) {
                    delete [] kerma_p;
                }
            }

            if (kerma) {
                delete kerma;
            }

            if (kerma_p) {
                for (int j=0; j<ngeom; j++) if (kerma_p[j]) {
                        delete kerma_p[j];
                }
                if (kerma_p) {
                    delete [] kerma_p;
                }
            }

            if (kerma) {
                delete kerma;
            }

            if (flug) {
                for (int j=0; j<ngeom; j++) if (flug[j]) {
                        delete flug[j];
                    }
                if (flug) {
                    delete [] flug;
                }
                if (flugT) {
                    delete [] flugT;
                }
            }
            delete [] geoms;
            delete [] fd_geoms;
            delete [] volume;
            delete [] volume;
            delete [] active_med;
            int j;
            for (j=0; j<ngeom; j++) if (transforms[j]) {
                    delete transforms[j];
                }
            if (transforms) {
                delete [] transforms;
            }
            for (j=0; j<ngeom; j++) {
                delete [] is_sensitive[j];
            }
            delete [] is_sensitive;
            for (j=0; j<ngeom; j++) {
                delete [] is_excluded[j];
            }
            delete [] is_excluded;
        }
        if (ncg > 0) {
            delete [] gind1;
            delete [] gind2;
            delete [] scg;
        }
        if (scg_kp) {
            for (int j=0; j<ngeom; j++) delete [] scg_kp[j];
            delete [] scg_kp;
        }
    };

    /*! Describe the application.  */
    void describeUserCode() const {
        egsInformation(
            "\n               *************************************************"
            "\n               *                                               *"
            "\n               *                  egs_kerma                    *"
            "\n               *                                               *"
            "\n               *************************************************"
            "\n\n");
        egsInformation("This is EGS_KermaApplication %s based on"
                       " EGS_AdvancedApplication %s\n\n",
                       egsSimplifyCVSKey(revision).c_str(),
                       egsSimplifyCVSKey(base_revision).c_str());

    };

    /*! Describe the simulation */
    void describeSimulation();

    /*! Initialize scoring.  */
    int initScoring();

    /*! Accumulate quantities of interest at run time */
    int ausgab(int iarg) {
        int np    = the_stack->np-1,
            ir    = the_stack->ir[np]-2,
            iq    = the_stack->iq[np];
        int np    = the_stack->np-1,
            ir    = the_stack->ir[np]-2,
            iq    = the_stack->iq[np];
        /* Photon about to be transported in geometry */
        if (iarg == BeforeTransport && !iq && ir >= 0) {
        if (iarg == BeforeTransport && !iq && ir >= 0) {
            /* Track-Length Kerma scoring (classic) */
            if (is_sensitive[ig][ir]) {
                if (!fd_geom) {
                    int       latch  = the_stack->latch[np];
                    EGS_Float E      = the_stack->E[np], gle = log(E),
                              emuen  = E_Muen_Rho->interpolateFast(gle),
                              wtstep = the_stack->wt[np]*the_epcont->tvstep,
                              weightedEmuen = wtstep*emuen;
                    kerma->score(ig,weightedEmuen);
                    if (kerma_r[ig]) {
                        kerma_r[ig]->score(ir,weightedEmuen);
                    }
                    if (kerma_p[ig] && (is_scatter_correction ? !latch : (latch != 0))) {
                        kerma_p[ig]->score(ir,weightedEmuen);
                        if (is_scatter_correction) {
                            Eph_sc_p += the_stack->wt[np]*E;
                            Nsc_p    += the_stack->wt[np];
                        }
                    }
                    // Track energy of scoring photons
                    Eph_sc += the_stack->wt[np]*E;
                    Nsc    += the_stack->wt[np];


                    //--------------------------------------------
                    // score photon fluence
                    //--------------------------------------------
                    if (flug) {
                        EGS_Float e = E;
                        if (flu_s) {
                            e = log(e);
                        }
                        EGS_Float ae;
                        int je;
                        if (e > flu_xmin && e <= flu_xmax) {
                            ae = flu_a*e + flu_b;
                            je = min((int)ae,flu_nbin-1);//je = (int) ae;
                            EGS_ScoringArray *aux = flug[ig];
                            aux->score(je,wtstep);
                            flugT[ig]->score(ir,wtstep);
                        }
                    }
                    else {
                        if (flugT) {
                            flugT[ig]->score(ir,wtstep);
                        }

                    }
                }
            }
            /* Kill photons in exclusion regions */
            /* Kill photons in exclusion regions */
            else if (is_excluded[ig][ir]) {
                the_epcont->idisc = -1;// i.e. discard after the step.
                the_stack->wt[np] = 0; // do not contribute energy deposition
            }
        }

        /********************************************************************
         * Flag scattered photons and all interaction products by
         * incrementing their latch, so that latch=0 always identifies an
         * unscattered primary.  Required by both IS (latch!=0 guard) and
         * score_primaries (Kpri/Kscat identification).  Done whenever
         * either feature is active so the two are fully independent.
         *********************************************************************/
        if ((score_primaries || imp_active) &&
            (iarg == EGS_Application::AfterPair    ||
             iarg == EGS_Application::AfterCompton ||
             iarg == EGS_Application::AfterPhoto   ||
             iarg == EGS_Application::AfterRayleigh)) {

            int npold = the_stack->npold-1;
            for (int ip = npold; ip <= np; ip++)
                ++the_stack->latch[ip];
        }

        /* Geometry importance: splitting and Russian roulette at region crossings.
         * prev_ir_imp is updated at every AfterTransport so that successive
         * boundary crossings within a single photon MFP use the immediately
         * preceding region, not the region from selectPhotonMFP().  Without
         * this update, $SELECT-PHOTON-MFP is called only once per MFP (at
         * :PNEWENERGY:), leaving prev_ir_imp stale for crossings 2, 3, ... */
        if (iarg == AfterTransport && !iq && ir >= 0) {
            int latch = the_stack->latch[np];
            if (latch && prev_ir_imp >= 0 && ir != prev_ir_imp
                    && ig < (int)region_importance.size()
                    && prev_ir_imp < (int)region_importance[ig].size()
                    && ir          < (int)region_importance[ig].size()) {

                EGS_Float I_old = region_importance[ig][prev_ir_imp];
                EGS_Float I_new = region_importance[ig][ir];
                EGS_Float ratio = I_new / I_old;
                EGS_Float I_old = region_importance[ig][prev_ir_imp];
                EGS_Float I_new = region_importance[ig][ir];
                EGS_Float ratio = I_new / I_old;

                if (ratio > 1.0 + 1e-10) {
                    /* Forward crossing (deeper): split.
                     * nsplit is the intended split factor (from the importance
                     * ratio); it sets the weight of every particle.  n_actual
                     * is capped to the available stack space so the simulation
                     * never aborts.  Crucially, the weight is always divided
                     * by nsplit (not n_actual): particles that don't fit are
                     * simply dropped, introducing a small downward bias only
                     * when the stack is genuinely full, rather than the large
                     * upward variance spikes that arise from over-weighted
                     * particles when the weight divisor is capped instead. */
                     * nsplit is the intended split factor (from the importance
                     * ratio); it sets the weight of every particle.  n_actual
                     * is capped to the available stack space so the simulation
                     * never aborts.  Crucially, the weight is always divided
                     * by nsplit (not n_actual): particles that don't fit are
                     * simply dropped, introducing a small downward bias only
                     * when the stack is genuinely full, rather than the large
                     * upward variance spikes that arise from over-weighted
                     * particles when the weight divisor is capped instead. */
                    int nsplit = (int)ratio;
                    if (rndm->getUniform() < (ratio - nsplit)) ++nsplit;
                    int avail    = MXSTACK - the_stack->np;
                    int n_actual = (nsplit > avail) ? avail : nsplit;
                    ++n_split_events;
                    if (n_actual < nsplit) {
                        ++n_cap_events;
                        int needed = the_stack->np + nsplit;
                        if (needed > max_stack_needed) max_stack_needed = needed;
                    }
                    EGS_Float new_wt = the_stack->wt[np] / nsplit;
                    if (n_actual == 0) {
                        /* Stack completely full — no copies can be created.
                         * Dividing the weight by nsplit without copies leaves
                         * near-zero-weight particles clogging the stack.
                         * Instead: Russian roulette with survival prob 1/nsplit.
                         * Survivors keep their weight intact and will be split
                         * properly once the stack has room.  Expected weight is
                         * (1/nsplit) × w = new_wt, so the estimator is unbiased. */
                        if (rndm->getUniform() > 1.0 / nsplit)
                            the_epcont->idisc = 1;  // kill — clears stack pressure
                        // survivor: wt[np] unchanged, will split at next opportunity
                    } else {
                        /* Partial or full split: all surviving particles carry
                         * w/nsplit.  Copies that don't fit are dropped
                         * (small downward bias only when heavily capped). */
                        the_stack->wt[np] = new_wt;
                    }
                    if (n_actual > 1) {
                        /* IS_COPY_FLAG is only needed when copies exist:
                         * it prevents the original from calling scoreInCV()
                         * again when EGSnrc's LIFO stack re-enters
                         * :PNEWENERGY: after the copies are processed.
                         * With no copies there is no re-entry, so the flag
                         * must not be set (it would suppress the next
                         * legitimate scoreInCV call). */
                        the_stack->latch[np] |= IS_COPY_FLAG;
                        EGS_Float x_=the_stack->x[np], y_=the_stack->y[np],
                                  z_=the_stack->z[np], u_=the_stack->u[np],
                                  v_=the_stack->v[np], w_=the_stack->w[np],
                                  E_=the_stack->E[np], dn=the_stack->dnear[np];
                        int ir_=the_stack->ir[np];
                        for (int k = 1; k < n_actual; ++k) {
                            int nn = the_stack->np;
                            the_stack->x[nn]=x_;  the_stack->y[nn]=y_;
                            the_stack->z[nn]=z_;  the_stack->u[nn]=u_;
                            the_stack->v[nn]=v_;  the_stack->w[nn]=w_;
                            the_stack->E[nn]=E_;  the_stack->wt[nn]=new_wt;
                            the_stack->iq[nn]=0;  the_stack->ir[nn]=ir_;
                            the_stack->latch[nn]=latch|IS_COPY_FLAG; the_stack->dnear[nn]=dn;
                            the_stack->latch[nn]=latch|IS_COPY_FLAG; the_stack->dnear[nn]=dn;
                            the_stack->np++;
                        }
                        /* BUG FIX (2026-08-11): the LAST copy pushed is now the
                         * top of stack, i.e. Fortran's np, and PHOTON continues
                         * transport with it WITHOUT re-entering :PNEWENERGY:.
                         * It therefore never calls selectPhotonMFP() here and
                         * never consumes its flag, which would later suppress a
                         * legitimate scoreInCV().  The original at np keeps its
                         * flag -- it is popped fresh at :PNEWENERGY:. */
                        the_stack->latch[the_stack->np - 1] &= ~IS_COPY_FLAG;
                    }
                }
                else if (ratio < 1.0 - 1e-10) {
                    /* Backward crossing (outward): Russian roulette */
                    if (rndm->getUniform() > ratio)
                        the_epcont->idisc = 1;       // kill
                    else
                        the_stack->wt[np] /= ratio;  // survivor: weight × I_old/I_new
                }
            }
            /* Track the last region crossed so the next AfterTransport call
             * computes the ratio relative to the immediately previous region,
             * not the region where the MFP was originally sampled. */
            prev_ir_imp = ir;
        }

        return 0;
    }

    /*! Simulate a single shower.
        We need to do special things and therefore reimplement this method.
     */
    int simulateSingleShower() {
        last_case = current_case;
        EGS_Vector x,u;

        setTimeIndex(-1);

        current_case = source->getNextParticle(rndm,p.q,p.latch,p.E,p.wt,x,u);

        // For dynamic geometries, update positions according to the current
        // time index, which may have been set by getNextParticle
        geometry->getNextGeom(rndm);

        if (p.q == 0) {
            Eph_ave += p.wt*p.E;
            Nph += p.wt;
        }
        else {
            Eel_ave += p.wt*p.E;
            Nel     += p.wt;
        }

        int err = startNewShower();
        if (err) {
            return err;
        }

        EGS_BaseGeometry *save_geometry = geometry;
        for (ig=0; ig<ngeom; ig++) {
            geometry = geoms[ig];
            if (fd_geoms[ig]) {
                fd_geom = fd_geoms[ig];
            }
            else {
                fd_geom = 0;
            }
            p.x = x;
            p.u = u;
            if (transforms[ig]) {
                transforms[ig]->transform(p.x);
                transforms[ig]->rotate(p.u);
            }
            int ireg = geometry->isWhere(p.x);
            if (ireg < 0) {
                EGS_Float t = 1e30;
                ireg = geometry->howfar(ireg,p.x,p.u,t);
                if (ireg >= 0) {
                    p.x += p.u*t;
                }
            }
            if (ireg >= 0) {
                p.ir = ireg;
                err = shower();
                if (err) {
                    return err;
                }
            }
        }
        err = finishShower();
        geometry = save_geometry;
        return err;
    };

    /*! Score Air-Kerma in Collecting Volume (CV)

        Ray-trace photon across geometry keeping track of path to scoring
        volume (CV). Once inside CV, determine its path across the CV and
        once it exits the CV, proceed to score kerma and fluence.

        If the CV is such that multiple entries are possible, e.g., photons
        entering or backscattering into hollow geometries, for instance a
        spherical or cylindrical shell, this method continues the
        ray-tracing to the next re-entry.

        Photons touching excluded region are discarded immediately.

        TODO: Use region labels to define sensitive regions

     */
    int scoreInCV() {

        int np    = the_stack->np-1;
        int np    = the_stack->np-1;

        if (the_stack->E[np] < the_bounds->pcut) {
            return 0;
        }

        int latch = the_stack->latch[np];

        // if (latch != 0) egsInformation("latch = %d\n",latch);

        int latch = the_stack->latch[np];

        // if (latch != 0) egsInformation("latch = %d\n",latch);

        // Track energy of scoring photons
        Eph_sc += the_stack->E[np]*the_stack->wt[np];
        Nsc    += the_stack->wt[np];
        if (score_primaries && !latch){
          Eph_sc_p += the_stack->E[np]*the_stack->wt[np];
          Nsc_p    += the_stack->wt[np];
        }
        if (score_primaries && !latch){
          Eph_sc_p += the_stack->E[np]*the_stack->wt[np];
          Nsc_p    += the_stack->wt[np];
        }

        EGS_Vector x(the_stack->x[np],the_stack->y[np],the_stack->z[np]);
        EGS_Vector u(the_stack->u[np],the_stack->v[np],the_stack->w[np]);

        int ireg = the_stack->ir[np]-2, newmed = geometry->medium(ireg);

        EGS_Float tstep;
        int inew;
        int imed = -1;
        EGS_Float gmfp, sigma = 0, cohfac = 1, mu_cv = 0;
        EGS_Float gle = the_epcont->gle, wt_att = 1, Lambda_to_CV = 0;
        double Lambda = 0, t_sc_tot = 0;
        double t_sc[2*n_scoring_r[ig]];
        int   ir_sc[2*n_scoring_r[ig]];
        int n_ir_sc = 0;
        bool inside_cv  = false, re_enters_cv = false, navigating = true;
        /* Ray-trace from current position to CV and keep track of path to
         * CV and path in the CV
         */
        while (navigating) {
            while (1) {
                if (is_excluded[ig][ireg]) {
                    break;
                }
                if (imed != newmed) {
                    imed = newmed;
                    if (imed >= 0) {
                        gmfp = i_gmfp[imed].interpolateFast(gle);
                        if (the_xoptions->iraylr) {
                            cohfac = i_cohe[imed].interpolateFast(gle);
                            gmfp *= cohfac;
                        }
                        sigma = 1/gmfp;
                    }
                    else {
                        sigma = 0;
                        cohfac = 1;
                    }
                }
                tstep = TSTEP_MAX;
                inew = geometry->howfar(ireg,x,u,tstep,&newmed);

                Lambda += tstep*sigma;// keep track of path outside scoring volume

                if (is_sensitive[ig][ireg]) {   //in cavity, get path through it
                    ir_sc[n_ir_sc]  = ireg;
                    t_sc[n_ir_sc]   = tstep;
                    t_sc_tot       += tstep;
                    n_ir_sc++;
                    if (!inside_cv) {
                        Lambda_to_CV = Lambda - tstep*sigma;
                        inside_cv = true;
                        mu_cv = sigma;
                    }
                    Lambda = Lambda - tstep*sigma;
                }

                if (inew < 0) {
                    break;    // outside geometry, stop and score
                }

                ireg = inew;
                x += u*tstep;

                // Leaves CV?
                if (inside_cv && !is_sensitive[ig][ireg]) {
                    // Does it re-enter CV?
                    tstep = TSTEP_MAX;
                    if (fd_geom->isInside(x) ||
                            fd_geom->howfar(-1,x,u,tstep,&newmed)>= 0) {
                        re_enters_cv = true;
                    }
                    break;
                }
            }
            if (inside_cv) {
                EGS_Float wt = the_stack->wt[np]*wt_att;
                EGS_Float emuen_rho  = E_Muen_Rho->interpolateFast(gle);
                EGS_Float exp_Lambda_to_CV = exp(-Lambda_to_CV),
                          exp_Lambda = exp_Lambda_to_CV,
                          exp_CV     = 1.0,
                          emuen = emuen_rho,
                          exp_Att, weightedExpAtt,
                          edepCV, weightedEdepCV;
                for (int i = 0; i < n_ir_sc; i++) {
                    exp_CV     = exp(-mu_cv*t_sc[i]);
                    exp_Att    = sigma ? exp_Lambda*(1-exp_CV)/mu_cv : exp_Lambda*t_sc[i];
                    edepCV     = emuen*exp_Att;
                    weightedEdepCV = wt*edepCV;
                    weightedExpAtt = wt*exp_Att;
                    //--------------------------------------------
                    // score kerma in scoring region
                    //--------------------------------------------
                    if (kerma_r[ig]) {
                        kerma_r[ig]->score(ir_sc[i],weightedEdepCV);
                    }
                    if (kerma_p[ig] && (is_scatter_correction ? !latch : (latch != 0))) {
                        kerma_p[ig]->score(ir_sc[i],weightedEdepCV);
                    }
                    //--------------------------------------------
                    // score photon fluence
                    //--------------------------------------------
                    if (flug) {
                        if (flugT) {
                            flugT[ig]->score(ir_sc[i],weightedExpAtt);
                        }
                        EGS_Float e = the_stack->E[np];
                        if (flu_s) {
                            e = log(e);
                        }
                        EGS_Float ae;
                        int je;
                        if (e > flu_xmin && e <= flu_xmax) {
                            ae = flu_a*e + flu_b;
                            je = min((int)ae,flu_nbin-1);
                            EGS_ScoringArray *aux = flug[ig];
                            aux->score(je,weightedExpAtt);
                            aux->score(je,weightedExpAtt);
                        }
                    }
                    else {
                        if (flugT) {
                            flugT[ig]->score(ir_sc[i],weightedExpAtt);
                            flugT[ig]->score(ir_sc[i],weightedExpAtt);
                        }

                    }

                    // Include as attenuation to next scoring region
                    exp_Lambda *= exp_CV;
                }
                //--------------------------------------------
                // score total kerma and fluence in CV
                //--------------------------------------------
                //edepCV     = emuen_rho*rho_cv[ig];// Data base contains E_muen/rho values
                //edepCV     = emuen_rho*rho_cv[ig];// Data base contains E_muen/rho values
                exp_CV     = exp(-mu_cv*t_sc_tot);
                exp_Att    = sigma ? exp_Lambda_to_CV*(1-exp_CV)/mu_cv : exp_Lambda_to_CV*t_sc_tot;
                edepCV     = emuen*exp_Att;
                kerma->score(ig,wt*edepCV);
                // Ray-tracing continues
                if (re_enters_cv) {
                    wt_att *= exp_Lambda;
                    Lambda_to_CV = 0;
                    Lambda = 0;
                    t_sc_tot = 0;
                    n_ir_sc = 0;
                    inside_cv = false;
                }
                else {
                    navigating = false;
                }
            }
            else {
                navigating = false;
            }
        }
        //==============================================================
        return 0;
    }

    /*! Output intermediate results to the .egsdat file. */
    int outputData() {
        int err = EGS_AdvancedApplication::outputData();
        if (err) {
            return err;
        }
        if (!kerma->storeState(*data_out)) {
            return 101;
        }
        for (int j=0; j<ngeom; j++) {
            if (kerma_r[j] && !kerma_r[j]->storeState(*data_out)) {
                return 108+2*j;
            }
            if (kerma_p[j] && !kerma_p[j]->storeState(*data_out)) {
                return 108+2*(ngeom+j);
            }
            if (kerma_p[j] && !kerma_p[j]->storeState(*data_out)) {
                return 108+2*(ngeom+j);
            }
        }
        if (ncg > 0) {
            for (int j=0; j<ncg; j++) {
                double aux = kerma->thisHistoryScore(gind1[j])*
                             kerma->thisHistoryScore(gind2[j]);
                (*data_out) << scg[j]+aux << "  ";
            }
            (*data_out) << endl;
            if (!data_out->good()) {
                return 104;
            }
        }
        if (scg_kp) {
            for (int j=0; j<ngeom; j++) {
                if (!scg_kp[j] || !kerma_r[j] || !kerma_p[j]) continue;
                int nr = geoms[j]->regions();
                for (int ir=0; ir<nr; ir++) {
                    double aux = kerma_r[j]->thisHistoryScore(ir)
                               * kerma_p[j]->thisHistoryScore(ir);
                    (*data_out) << scg_kp[j][ir]+aux << "  ";
                }
                (*data_out) << endl;
            }
            if (!data_out->good()) return 105;
        }
        if (flug) {
            for (int j=0; j<ngeom; j++) {
                if (!flug[j]->storeState(*data_out)) {
                    return 108+4*(ngeom+j);
                    return 108+4*(ngeom+j);
                }
                if (!flugT[j]->storeState(*data_out)) {
                    return 108+8*(ngeom+j);
                    return 108+8*(ngeom+j);
                }
            }
        }

        (*data_out) << Eph_ave << " " << Nph << " "
                    << Eel_ave << " " << Nel << " "
                    << Eph_sc  << " " << Nsc << " "
                    << Eph_sc_p  << " " << Nsc_p << " "
                    << n_split_events << " " << n_cap_events << " "
                    << max_stack_needed << endl;
        if (!data_out->good()) {
            return 1031;
        }

        data_out->flush();
        delete data_out;
        data_out = 0;
        return 0;
    };

    /*! Read results from a .egsdat file. */
    int readData() {
        int err = EGS_AdvancedApplication::readData();
        if (err) {
            return err;
        }
        if (!kerma->setState(*data_in)) {
            return 101;
        }
        for (int j=0; j<ngeom; j++) {
            if (kerma_r[j] && !kerma_r[j]->setState(*data_in)) {
                return 108+2*j;
            }
            if (kerma_p[j] && !kerma_p[j]->setState(*data_in)) {
                return 108+2*(ngeom+j);
            }
            if (kerma_p[j] && !kerma_p[j]->setState(*data_in)) {
                return 108+2*(ngeom+j);
            }
        }
        if (ncg > 0) {
            for (int j=0; j<ncg; j++) {
                (*data_in) >> scg[j];
            }
            if (!data_in->good()) {
                return 104;
            }
        }
        if (scg_kp) {
            for (int j=0; j<ngeom; j++) {
                if (!scg_kp[j] || !kerma_r[j] || !kerma_p[j]) continue;
                int nr = geoms[j]->regions();
                for (int ir=0; ir<nr; ir++) (*data_in) >> scg_kp[j][ir];
                if (!data_in->good()) return 105;
            }
        }
        if (flug) {
            for (int j=0; j<ngeom; j++) {
                if (!flug[j]->setState(*data_in)) {
                    return 108+4*(ngeom+j);
                    return 108+4*(ngeom+j);
                }
                if (!flugT[j]->setState(*data_in)) {
                    return 108+8*(ngeom+j);
                    return 108+8*(ngeom+j);
                }
            }
        }

        (*data_in) >> Eph_ave >> Nph >> Eel_ave >> Nel >> Eph_sc >> Nsc >> Eph_sc_p >> Nsc_p
                   >> n_split_events >> n_cap_events >> max_stack_needed;
        if (!data_in->good()) {
            return 1031;
        }

        return 0;
    };

    /*! Reset the variables used for accumulating results */
    void resetCounter() {
        EGS_AdvancedApplication::resetCounter();
        kerma->reset();
        for (int j=0; j<ngeom; j++) {
            if (kerma_r[j]) {
                kerma_r[j]->reset();
            }
            if (kerma_p[j]) {
                kerma_p[j]->reset();
            }
            if (kerma_p[j]) {
                kerma_p[j]->reset();
            }
        }
        if (ncg > 0) {
            for (int j=0; j<ncg; j++) {
                scg[j] = 0;
            }
        }
        if (scg_kp) {
            for (int j=0; j<ngeom; j++) {
                if (!scg_kp[j]) continue;
                int nr = geoms[j]->regions();
                for (int ir=0; ir<nr; ir++) scg_kp[j][ir] = 0;
            }
        }
        if (flug) {
            for (int j=0; j<ngeom; j++) {
                flug[j]->reset();
                flugT[j]->reset();
            }
        }

        Eph_sc  = 0;
        Nsc = 0;
        Eph_sc_p  = 0;
        Nsc_p = 0;
        Eph_sc_p  = 0;
        Nsc_p = 0;
        Eph_ave = 0;
        Nph = 0;
        Eel_ave = 0;
        Nel = 0;
        n_split_events  = 0;
        n_cap_events    = 0;
        max_stack_needed = 0;

    };

    /*! Add simulation results */
    int addState(istream &data) {
        int err = EGS_AdvancedApplication::addState(data);
        if (err) {
            return err;
        }
        EGS_ScoringArray ktmp(ngeom);
        if (!ktmp.setState(data)) {
            return 101;
        }
        (*kerma) += ktmp;
        for (int j=0; j<ngeom; j++) {
            if (kerma_r[j]) {
                EGS_ScoringArray ktmp_r(kerma_r[j]->regions());
                if (!ktmp_r.setState(data)) {
                    return 108+2*j;
                }
                (*kerma_r[j]) += ktmp_r;
            }
            if (kerma_p[j]) {
                EGS_ScoringArray ktmp_p(kerma_p[j]->regions());
                if (!ktmp_p.setState(data)) {
                    return 108+2*(ngeom+j);
                }
                (*kerma_p[j]) += ktmp_p;
            }
            if (kerma_p[j]) {
                EGS_ScoringArray ktmp_p(kerma_p[j]->regions());
                if (!ktmp_p.setState(data)) {
                    return 108+2*(ngeom+j);
                }
                (*kerma_p[j]) += ktmp_p;
            }
        }
        if (ncg > 0) {
            for (int j=0; j<ncg; j++) {
                double tmp;
                data >> tmp;
                if (!data.good()) {
                    return 104;
                }
                scg[j] += tmp;
            }
        }
        if (scg_kp) {
            for (int j=0; j<ngeom; j++) {
                if (!scg_kp[j] || !kerma_r[j] || !kerma_p[j]) continue;
                int nr = geoms[j]->regions();
                for (int ir=0; ir<nr; ir++) {
                    double tmp; data >> tmp;
                    if (!data.good()) return 105;
                    scg_kp[j][ir] += tmp;
                }
            }
        }
        if (flug) {
            EGS_ScoringArray tg(flu_nbin);
            EGS_ScoringArray tgT(ngeom);
            for (int j=0; j<ngeom; j++) {
                if (!tg.setState(data)) {
                    return 108+4*(ngeom+j);
                    return 108+4*(ngeom+j);
                }
                (*flug[j]) += tg;
                if (!tgT.setState(data)) {
                    return 108+8*(ngeom+j);
                    return 108+8*(ngeom+j);
                }
                (*flugT[j]) += tgT;
            }
        }

        EGS_Float aux_Eph_ave, aux_Nph, aux_Eel_ave, aux_Nel, aux_Eph_sc, aux_Nsc, aux_Eph_sc_p, aux_Nsc_p;
        long long aux_n_split, aux_n_cap;
        int aux_max_needed;
        data >> aux_Eph_ave >> aux_Nph >> aux_Eel_ave >> aux_Nel >> aux_Eph_sc >> aux_Nsc >> aux_Eph_sc_p >> aux_Nsc_p
             >> aux_n_split >> aux_n_cap >> aux_max_needed;
        if (!data.good()) {
            return 1036;
        }

        Eph_sc_p  += aux_Eph_sc_p;
        Nsc_p     += aux_Nsc_p;
        Eph_sc_p  += aux_Eph_sc_p;
        Nsc_p     += aux_Nsc_p;
        Eph_sc  += aux_Eph_sc;
        Nsc     += aux_Nsc;
        Eph_ave += aux_Eph_ave;
        Nph     += aux_Nph;
        Eel_ave += aux_Eel_ave;
        Nel     += aux_Nel;
        n_split_events  += aux_n_split;
        n_cap_events    += aux_n_cap;
        if (aux_max_needed > max_stack_needed) max_stack_needed = aux_max_needed;

        return 0;
    };

    /*! Output the results of a simulation. */
    void outputResults() {

        EGS_Float F = current_case / getFluence();

        /* Compute energy averages in-place before printing. */
        const bool has_src_ph = Eph_ave  > kermaEpsilon && Nph   > kermaEpsilon;
        const bool has_src_el = Eel_ave  > kermaEpsilon && Nel   > kermaEpsilon;
        const bool has_sc     = Eph_sc   > kermaEpsilon && Nsc   > kermaEpsilon;
        const bool has_sc_p   = Eph_sc_p > kermaEpsilon && Nsc_p > kermaEpsilon;
        if (has_src_ph) Eph_ave  /= Nph;
        if (has_src_el) Eel_ave  /= Nel;
        if (has_sc)     Eph_sc   /= Nsc;
        if (has_sc_p)   Eph_sc_p /= Nsc_p;

        egsInformation("===========================================================\n"
                       " Simulation statistics\n"
                       "===========================================================\n\n");

        EGS_Float flu = source->getFluence();
        /* Sources that return only a particle count (isotropic, beam, point,
         * phase-space, ...) have getFluence() == current_case.  Only parallel
         * and collimated sources divide by area or distance² and return a
         * true fluence per cm².  Distinguish by exact equality with the case
         * counter (both are doubles for count-mode sources). */
        bool is_fluence = (flu != (EGS_Float)current_case);

        egsInformation(" %-24s %lld\n",
                       "Histories simulated :", current_case);
        if (is_fluence)
            egsInformation(" %-24s %.6g cm^-2\n\n",
                           "Source fluence :", flu);
        else
            egsInformation(" %-24s %.6g\n\n",
                           "Source particles :", flu);

        if (has_src_ph || has_src_el) {
            egsInformation(" Source particles\n");
            if (has_src_ph)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "Photons :",   Eph_ave, Nph);
            if (has_src_el)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "Electrons :", Eel_ave, Nel);
            egsInformation("\n");
        }

        if (has_sc || has_sc_p) {
            egsInformation(" Scoring photons\n");
            if (has_sc)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "All :",       Eph_sc,   Nsc);
            if (has_sc_p)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "Primaries :", Eph_sc_p, Nsc_p);
            egsInformation("\n");
        if (has_sc || has_sc_p) {
            egsInformation(" Scoring photons\n");
            if (has_sc)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "All :",       Eph_sc,   Nsc);
            if (has_sc_p)
                egsInformation("   %-22s %8.4f MeV   %.4e particles\n",
                               "Primaries :", Eph_sc_p, Nsc_p);
            egsInformation("\n");
        }

        if (n_split_events > 0) {
            egsInformation(" Importance sampling (IS)\n");
            egsInformation("   %-22s %lld\n",
                           "Splitting events :", n_split_events);
            egsInformation("   %-22s %lld   (%.3g%%)\n",
                           "Capped events :", n_cap_events,
            egsInformation(" Importance sampling (IS)\n");
            egsInformation("   %-22s %lld\n",
                           "Splitting events :", n_split_events);
            egsInformation("   %-22s %lld   (%.3g%%)\n",
                           "Capped events :", n_cap_events,
                           100.0 * n_cap_events / n_split_events);

            if (n_cap_events > 0)
                egsInformation("   %-22s %d slots  =>  recommend MXSTACK >= %d  (current: %d)\n",
                               "Max stack deficit :",
                               max_stack_needed - MXSTACK, max_stack_needed, MXSTACK);
            else
                egsInformation("   %-22s none\n",
                               "Max stack deficit :");
            else
                egsInformation("   %-22s none\n",
                               "Max stack deficit :");
            egsInformation("\n");
        }

        outputKermaResults(F);

        if (flug || flugT) {
            outputFluenceResults(F);
        }

    };

    /*! Output the dosimetry results of a simulation. */
    void outputKermaResults(EGS_Float F) {
    void outputKermaResults(EGS_Float F) {
        /************************************************************/
        /* Print out kerma in scoring volume regions and the total. */
        /************************************************************/

        /* Convert to Gy and normalize to actual source fluence */
        /* Convert to Gy and normalize to actual source fluence */
        EGS_Float MeVtoJgtokg = 1.6021773e-10, // energy and mass conversion
                  normD = MeVtoJgtokg*F;
        /* Auxiliary ouput variables*/
        /* Auxiliary ouput variables*/
        int irmax_digits = getDigits(max_sc_reg),
            max_medl     = getMaxMedLength();
        int count = 0;
        string line;
        string med_name;
        double r, dr, r_p, dr_p, fe, dfe;
        double dr_frac, drp_frac;   // fractional (not percent) relative uncertainties
        double BUF, dBUF;           // buildup factor and its percent relative uncertainty
        const char *second_col = is_scatter_correction ? "Kpri" : "Kscat";
        int nreg = 0;

        egsInformation("\n                         =========================\n"
                         "                           Kerma scoring summary\n"
                         "                         =========================\n\n");

        /* Compute deposited energy and dose */
        char col[128];
        for (int j=0; j<ngeom; j++) {
            bool per_particle = (F == 1),
                 with_pri     = kerma_p[j],
                 with_flu     = flugT && flugT[j];
            if (per_particle) {
                egsInformation("\n==> Calculation summary (per particle) in geometry: %s\n\n",
                               geoms[j]->getName().c_str());
            }
            else {
                egsInformation("\n==> Calculation summary (per fluence) in geometry: %s\n\n",
                               geoms[j]->getName().c_str());
            }
            /* Table header: volume only if verbose, primary kerma and
             * integral fluence columns only if scored
             */
            snprintf(col,sizeof(col),"  %*s",irmax_digits,"ir");
            string header = col;
            if (verbose) {
                snprintf(col,sizeof(col)," %-12s","V/cm3");
                header += col;
            }
            snprintf(col,sizeof(col)," %-26s",per_particle ? "K/[Gy]" : "K/[Gy*cm2]");
            header += col;
            if (with_pri) {
                snprintf(col,sizeof(col)," %-26s %-26s",
                         per_particle ? "Kpri/[Gy]" : "Kpri/[Gy*cm2]","K/Kpri");
                header += col;
            }
            if (with_flu) {
                snprintf(col,sizeof(col)," %-26s %s","Flu/[cm-2]",
                         "(muen/rho)=K/Flu/Eave[cm^2/g]");
                header += col;
            }
            egsInformation("%s\n",header.c_str());
            line.append(header.length()-2,'-');
            egsInformation("  %s\n",line.c_str());
            /****************************************************/
            /* Output kerma in regions */
            /****************************************************/
            if (kerma_r[j] || kerma_p[j]) {
            /****************************************************/
            /* Output kerma in regions */
            /****************************************************/
            if (kerma_r[j] || kerma_p[j]) {
                nreg = geoms[j]->regions();
                for (int ir = 0; ir < nreg; ir++) {
                    if (is_sensitive[j][ir]) {
                        EGS_Float v = volume[j][ir];
                        /* Total kerma */
                        if (kerma_r[j]) {
                            kerma_r[j]->currentResult(ir, r, dr);
                            if (r > 0) {
                                dr_frac = dr/r;
                                dr = 100.*dr_frac;
                                if (dr < 100.*kermaEpsilon) dr = 100.0;
                            } else {
                                r = 0.0; dr = 100.0; dr_frac = 1.0;
                            }
                        } else {
                            r = 0.0; dr = 100.0; dr_frac = 1.0;
                        }
                        /* Second score: Kpri (primary mode) or Kscat (scatter mode) */
                        BUF = 0.0; dBUF = 0.0;
                        if (kerma_p[j]) {
                            kerma_p[j]->currentResult(ir, r_p, dr_p);
                            if (r_p > 0) {
                                drp_frac = dr_p/r_p;
                                dr_p = 100.*drp_frac;
                                if (dr_p < 100.*kermaEpsilon) { dr_p = 0.0; drp_frac = 0.0; }
                            } else {
                                r_p = 0.0; dr_p = 100.0; drp_frac = 1.0;
                            }
                            /* Correlated K/Kpri */
                            if (r > 0 && r_p > 0) {
                                /* rc = cov(K,q)/(K*q) — relative covariance, NOT Pearson r;
                                   unbounded, do not clamp to [-1,1] */
                                double rc = 0;
                                if (scg_kp && scg_kp[j] && current_case > 1)
                                    rc = (scg_kp[j][ir]/(r*r_p*current_case) - 1.0)
                                         / (current_case - 1.0);
                                double d2 = dr_frac*dr_frac + drp_frac*drp_frac - 2.0*rc;
                                if (is_scatter_correction) {
                                    BUF  = r / r_p;
                                    dBUF = (d2 > 0) ? 100.0*sqrt(d2) : 0.0;
                                } else {
                                    double r_pri = r - r_p;
                                    if (r_pri > 0) {
                                        BUF  = r / r_pri;
                                        dBUF = (d2 > 0) ? 100.0*fabs(BUF-1.0)*sqrt(d2) : 0.0;
                                    }
                                }
                            }
                        } else {
                            r_p = 0.0; dr_p = 100.0; drp_frac = 1.0;
                        }
                        /* Fluence statistics */
                        if (with_flu) {
                            flugT[j]->currentResult(ir,fe,dfe);
                            if (fe > 0) {
                                dfe = 100*dfe/fe;
                            }
                            else {
                                dfe = 100;
                            }
                        }

                        /* Output */
                        snprintf(col,sizeof(col),"  %*d",irmax_digits,ir);
                        string row = col;
                        if (verbose) {
                            snprintf(col,sizeof(col)," %12.6e",v);
                            row += col;
                        }
                        snprintf(col,sizeof(col)," %12.6e +/- %-8.4f%%",r*normD/v,dr);
                        row += col;
                        if (with_pri) {
                            snprintf(col,sizeof(col)," %12.6e +/- %-8.4f%% %12.6e +/- %-8.4f%%",
                                     r_p*normD/v,dr_p,r_p > 0 ? r/r_p : 0.0,sqrt(dr*dr+dr_p*dr_p));
                            row += col;
                        }
                        if (with_flu) {
                            snprintf(col,sizeof(col)," %12.6e +/- %-8.4f%% %12.6e +/- %-8.4f%%",
                                     fe*F/v,dfe,fe > 0 ? r/(fe*Eph_sc) : 0.0,
                                     sqrt(dr*dr+dfe*dfe));
                            row += col;
                        }
                        egsInformation("%s\n",row.c_str());
                    }
                }
                egsInformation("  %s\n",line.c_str());
            }
            /****************************************************/
            /* Output total kerma in whole scoring volume */
            /****************************************************/
            kerma->currentResult(j,r,dr);
            if (r > 0) {
                dr = dr/r;
                if (dr < kermaEpsilon) {
                    dr = 1.0;
                }
            }
            else {
                dr=1.0;
            }

            if (verbose) {
                egsInformation("  Total: %12.6e %12.6e +/- %-8.4f%%\n",
                               volume_cv[j],r*normD/volume_cv[j],dr*100.);
            }
            else {
                egsInformation("  Total: %12.6e +/- %-8.4f%%\n",
                               r*normD/volume_cv[j],dr*100.);
            }
            egsInformation("  %s\n",line.c_str());
            count = 0;
            line.clear();// reset line
        }

        egsInformation("\n\n");
        /******************************************************************************/
        /* Print out Kerma ratio in the whole scoring volume of correlated geometries */
        /******************************************************************************/
        if (ncg > 0) {
            egsInformation("%-20s %-20s    KERMA ratio\n","Geometry 1", "Geometry 2");

            for (int j=0; j<ncg; j++) {
                double r1,dr1,r2,dr2;
                kerma->currentResult(gind1[j],r1,dr1);
                kerma->currentResult(gind2[j],r2,dr2);
                if (r1 > 0 && r2 > 0) {
                    /* rc = cov(K1,K2)/(K1*K2) — relative covariance, NOT Pearson r;
                       unbounded, do not clamp to [-1,1] */
                    double rc=(scg[j]/(r1*r2*current_case)-1)/(current_case-1);
                    dr1 /= r1;
                    dr2 /= r2;
                    double dr = dr1*dr1 + dr2*dr2 - 2*rc;
                    if (dr > 0) {
                        dr = sqrt(dr);
                    }
                    double r = r1*volume_cv[gind2[j]]/(r2*volume_cv[gind1[j]]);
                    egsInformation("%-20s %-20s     %-11.8lg +/- %-10.8lg [%-10.6lf%%]\n",
                                   geoms[gind1[j]]->getName().c_str(),
                                   geoms[gind2[j]]->getName().c_str(),r,r*dr,100.*dr);
                }
                else {
                    egsInformation("zero dose\n");
                }
            }

        }
    }

    /*! Output the fluence results of a simulation. */
    void outputFluenceResults(const EGS_Float &F) {

        /* Grace header */
        /* Grace header */
        string spe_name = constructIOFileName(".agr",true);
        ofstream spe_output(spe_name.c_str());
        if (flug) {
            spe_output << "# Photon fluence \n";
            spe_output << "# \n";
            spe_output << "@    legend 0.2, 0.8\n";
            spe_output << "@    legend box linestyle 0\n";
            spe_output << "@    legend font 4\n";
            spe_output << "@    xaxis  label \"energy / MeV\"\n";
            spe_output << "@    xaxis  label char size 1.560000\n";
            spe_output << "@    xaxis  label font 4\n";
            spe_output << "@    xaxis  ticklabel font 4\n";
            spe_output << "@    yaxis  label \"fluence / MeV\\S-1\\Ncm\\S-2\"\n";
            spe_output << "@    yaxis  label char size 1.560000\n";
            spe_output << "@    yaxis  label font 4\n";
            spe_output << "@    yaxis  ticklabel font 4\n";
            spe_output << "@    title \""<< output_file <<"\"\n";
            spe_output << "@    title font 4\n";
            spe_output << "@    title size 1.500000\n";
            spe_output << "@    subtitle \"pegs4 data: "<< pegs_file <<"\"\n";
            spe_output << "@    subtitle font 4\n";
            spe_output << "@    subtitle size 1.000000\n";
        }

        egsInformation("\n\n                         ==========================\n"
                           "                           Photon fluence summary\n"
                           "                         ==========================\n\n");
        double fe,dfe,fp,dfp;
        for (int j=0; j<ngeom; j++) {
            egsInformation("\n   Geometry: %s \n",geoms[j]->getName().c_str());
            if (flugT && flugT[j]) {
                int count = 0;
                int nreg = geoms[j]->regions();
                int irmax_digits = getDigits(max_sc_reg);
                egsInformation(
                    "  %*s      V/cm3          Flu/[cm-2]         %n\n",
                    irmax_digits,"ir",&count);
                string line;
                line.append(count,'-');
                egsInformation("  %s\n",line.c_str());
                for (int ir = 0; ir < nreg; ir++) {
                    if (is_sensitive[j][ir]) {
                        EGS_Float normT = F/volume[j][ir];
                        flugT[j]->currentResult(ir,fe,dfe);
                        if (fe > 0) {
                            dfe = 100*dfe/fe;
                        }
                        else {
                            dfe = 100;
                        }
                        egsInformation("  %*d  %12.6e %12.6e +/- %-8.4f%%\n",
                                       irmax_digits, ir, volume[j][ir], fe*normT, dfe);
                    }
                }
            }

            if (flug) {
                /* Diff. fluence currently in whole scoring volume */
                EGS_Float normV = F/volume_cv[j];
                EGS_Float norm, expbw, DE;
                if (flu_s) {
                    expbw = exp(1.0/flu_a);// exp{log(Emax/Emin)/Nbin}
                }
                else {
                    norm = normV*flu_a; //per unit bin width (linear scale)
                }
                spe_output<<"@    s"<<j<<" errorbar linestyle 0\n";
                spe_output<<"@    s"<<j<<" legend \""<<
                          geoms[j]->getName().c_str()<<"\"\n";
                spe_output<<"@target G0.S"<<j<<"\n";
                spe_output<<"@type xydy\n";
                if (verbose) egsInformation("\n"
                               "   Emid/MeV    dFlu/dE/[MeV-1/cm2]   DFlu/[MeV-1/cm2]\n"
                               "   --------------------------------------------------\n");
                for (int i=0; i<flu_nbin; i++) {
                    flug[j]->currentResult(i,fe,dfe);
                    EGS_Float e = (i+0.5-flu_b)/flu_a;
                    if (flu_s) {
                        e = exp(e);
                        DE    = exp(flu_xmin)*pow(expbw,i)*(expbw-1);
                        norm  = normV/DE; //per unit bin width (log scale)
                    }
                    spe_output<<e<<" "<<fe *norm<<" "<<dfe *norm<< "\n";
                    if (verbose)
                       egsInformation("%11.6f  %14.6e      %14.6e\n",
                    if (verbose)
                       egsInformation("%11.6f  %14.6e      %14.6e\n",
                                   e,fe*norm,dfe*norm);
                }
                spe_output << "&\n";
            }
        }
    }

    // determine maximum medium name length
    int getMaxMedLength() {
        char buf[32];
        int count = 0;
        int imed=0, max_medl = -1;
        for (imed=0; imed < getnMedia(); imed++) {
            sprintf(buf,"%s%n",getMediumName(imed),&count);
            if (count > max_medl) {
                max_medl = count;
            }
        }
        return max_medl;
    }

    /*! Get number of digits of the_int.  */
    int getDigits(int the_int) {
        int imax = 10;
        while (the_int>=imax) {
            imax*=10;
        }
        return (int)log10((float)imax);
    };
    /*! Get the current simulation result for first geometry.  */
    void getCurrentResult(double &sum, double &sum2, double &norm,
                          double &count) {
        count = current_case;
        double flu = source->getFluence(),
               vCV = kerma_r[0] ? volume[0][active_reg]:volume_cv[0];
        norm = flu > 0 ? 1.602e-10*count/(flu*vCV) : 0;
        if (kerma_r[0]) {
            kerma_r[0]->currentScore(active_reg,sum,sum2);
        }
        else {
            kerma->currentScore(0,sum,sum2);
        }
    };

    /* Select photon mean-free-path */
    void selectPhotonMFP(EGS_Float &dpmfp) {
        int np = the_stack->np-1;
        EGS_Vector x(the_stack->x[np],the_stack->y[np],the_stack->z[np]);
        EGS_Vector u(the_stack->u[np],the_stack->v[np],the_stack->w[np]);
        int ireg   = the_stack->ir[np]-2, newmed = geometry->medium(ireg);
        prev_ir_imp = ireg;  // snapshot for crossing detection in AfterTransport

        /* IS_COPY_FLAG is set on both IS copies and the original particle when a
         * split fires.  EGSnrc's LIFO stack re-enters :PNEWENERGY: for the
         * original after processing the copies; the original already had
         * scoreInCV() called from its MFP start, so this re-entry must be
         * suppressed.  Copies likewise must not re-score from the split point.
         * The flag is cleared here so post-interaction MFPs score normally. */
        bool is_copy = the_stack->latch[np] & IS_COPY_FLAG;
        if (is_copy) the_stack->latch[np] &= ~IS_COPY_FLAG;

        EGS_Float tstep = TSTEP_MAX;
        //******************************************************************
        // FD Track-length kerma estimation for photons entering or aimed
        // at the collecting volume. It requires an FD geometry to direct
        // the ray-tracing. Photons touching an exclusion region are
        // killed, and hence not included. Photons inside this geometry or
        // any scoring region are also ray-traced.
        // the ray-tracing. Photons touching an exclusion region are
        // killed, and hence not included. Photons inside this geometry or
        // any scoring region are also ray-traced.
        //******************************************************************
        if (!is_copy && fd_geom &&  // TAKES ALL PHOTONS !!!
                (is_sensitive[ig][ireg] ||
                 fd_geom->howfar(-1,x,u,tstep,&newmed)>= 0 ||
                 fd_geom->isInside(x))) {
            /* Photon in or aimed at cavity */
            /* Photon in or aimed at cavity */
            int errK = scoreInCV();
        }
        EGS_I64 iraw = rndm->getUInt64();
        if (iraw) {
            /* 64-bit integer path: τ_max = 64·ln2 ≈ 44.4 mfp (xoshiro256++) */
            dpmfp = -log((double)(unsigned long long)iraw) + 64.0*log(2.0);
        }
        else {
            /* Fallback for ranmar (getUInt64 returns 0) or the 1/2^64 zero case */
            dpmfp = -log(1 - rndm->getUniform());
        }
        return;

    };

protected:

    /*! Start a new shower.  */
    int startNewShower() {
        int res = EGS_Application::startNewShower();
        if (res) {
            return res;
        }
        if (current_case != last_case) {
            if (ncg > 0) {
                for (int j=0; j<ncg; j++)
                    scg[j] += kerma->thisHistoryScore(gind1[j])*
                              kerma->thisHistoryScore(gind2[j]);
            }
            if (scg_kp) {
                for (int j=0; j<ngeom; j++) {
                    if (!scg_kp[j] || !kerma_r[j] || !kerma_p[j]) continue;
                    int nr = geoms[j]->regions();
                    for (int ir=0; ir<nr; ir++)
                        scg_kp[j][ir] += kerma_r[j]->thisHistoryScore(ir)
                                       * kerma_p[j]->thisHistoryScore(ir);
                }
            }
            kerma->setHistory(current_case);
            for (int j=0; j<ngeom; j++) {
                if (kerma_r[j]) {
                    kerma_r[j]->setHistory(current_case);
                }
                if (kerma_p[j]) {
                    kerma_p[j]->setHistory(current_case);
                }
                if (kerma_p[j]) {
                    kerma_p[j]->setHistory(current_case);
                }
            }
            if (flug) {
                for (int j=0; j<ngeom; j++) {
                    flug[j]->setHistory(current_case);
                    flugT[j]->setHistory(current_case);
                }
            }
            last_case = current_case;
        }
        return 0;
    };

private:

    void outputSensitiveRegions(const int &igeom, const bool *isScoring);

    int              ngeom;     // number of geometries to calculate
    // quantities of interest
    int              ig;        // current geometry index

    int              ncg;       // number of correlated geometry pairs.
    int              *gind1,
                     *gind2;    // indices of correlated geometries

    double           *scg;      // sum(kerma(gind1[j])*kerma(gind2[j]);

    EGS_BaseGeometry **geoms;   // geometries for which to calculate the
    // quantites of interest.
    EGS_AffineTransform **transforms;
    // transformations to apply before transporting
    // for each geometry
    bool          **is_sensitive; // array of flags for each region in each
    // geometry, which is true if the region
    // belongs to the collecting volume and false otherwise

    bool          **is_excluded;// array of flags for each region in each
    // geometry, which is true if the region
    // is excludedd, false otherwise

    EGS_ScoringArray *kerma;    // total kerma per geometry
    EGS_ScoringArray **kerma_r; // total kerma per region
    EGS_ScoringArray **kerma_p; // second score: Kpri (correction mode) or Kscat (scatter mode)
    double           **scg_kp;  // cross-term Sum(k_i*q_i) per geometry/region for correlated K/Kpri

    EGS_Interpolator *E_Muen_Rho;

    /****************************************************************/

    EGS_ScoringArray **flug;    // Differential fluence in ALL scoring regions
    EGS_ScoringArray **flugT;   // Integral fluence in EACH scoring region
    EGS_Float       flu_a,
                    flu_b,
                    flu_xmin,
                    flu_xmax;
    int             flu_s,
                    flu_nbin;
    EGS_Float      *volume_cv;    // total volume of scoring volume [cm3]
    EGS_Float       **volume;     // volumes of the CV regions [cm3]
    int            *n_scoring_r; // Number of scoring regions in geometry.
    int             max_sc_reg;  // Largest scoring region in all geometries
    int             active_reg;  // Scoring region in first geometry shown in progress
    int            *active_med;  // Scoring medium in each geometry

    /*! Force-Detection geometry.
      If no FD geometry defined, kerma scoring only done when photons
      enter scoring regions. If an FD geometry is defined photons AIMED
      AT or INSIDE that geometry score a contribution weighted by
      the probability of reaching the scoring volume via a ray-tracing algorithm.
      Photons already in a scoring region are also ray-traced if an FD geometry
      is defined.
      NOTE: Although one could use an input flag to set FD on or off independently of
            the definition of an FD geometry, thus ray-tracing everywhere, it is useful to
            require the definition of an FD geometry (which can also be the whole geometry).
            Ideally, the FD geometry sets the direction in which ray-tracing is done, and
            hence should be judciously chosen to avoid wasting time ray-tracing particles
            that never hit a scoring region.
     */
    EGS_BaseGeometry *fd_geom;  // Global FD geometry
    EGS_BaseGeometry **fd_geoms;// Individual FD geometries

    EGS_Float Eph_ave; // Mean source photon energy
    EGS_Float Nph;     // Number of source photons
    EGS_Float Eel_ave; // Mean source electron energy
    EGS_Float Nel;     // Number of source electrons
    EGS_Float Eph_sc;  // Mean scoring photon energy
    EGS_Float Eph_sc_p;  // Mean scoring photon energy
    EGS_Float Eph_sc_p;  // Mean scoring photon energy
    EGS_Float Nsc;     // Number of scoring photons
    EGS_Float Nsc_p;   // Number of scoring primary photons

    /* Classification variables */
    EGS_Float m_primary,
              m_tot;

    /* Auxiliary input variables*/
    bool      score_primaries,
              is_scatter_correction, // true (default): score Kpri; false: score Kscat
              verbose;

    /* Geometry importance splitting / Russian roulette */
    vector<vector<EGS_Float>> region_importance; // [ig][ir], default 1.0
    int                       prev_ir_imp;        // region at start of current step
    bool                      imp_active;         // true when any region importance != 1

    /* IS stack-capping diagnostics */
    long long n_split_events;   // total splitting events (nsplit > 1)
    long long n_cap_events;     // events where n_actual < nsplit (stack too full)
    int       max_stack_needed; // max(np + nsplit) over all capping events

    /* Flag set on both the original and all IS copies when a split occurs.
     * EGSnrc's LIFO stack re-enters :PNEWENERGY: for the original particle
     * after processing its copies, which would call scoreInCV() again from
     * the split boundary — double-counting the FD contribution already scored
     * from the MFP start.  Setting the flag on the original as well suppresses
     * that re-entry call.  selectPhotonMFP() clears the flag so that
     * post-interaction MFPs (genuinely new physics) score normally.
     * Bit 30 is used to stay clear of physics latch bits. */
    static const int IS_COPY_FLAG = 1 << 30;

    static string revision;
};

string EGS_KermaApplication::revision = "$Revision: 1.1 $";

extern __extc__  void
F77_OBJ_(select_photon_mfp,SELECT_PHOTON_MFP)(EGS_Float *dpmfp) {
    EGS_Application *a = EGS_Application::activeApplication();
    EGS_KermaApplication *app = dynamic_cast<EGS_KermaApplication *>(a);
    if (!app) egsFatal("select_photon_mfp called with active application "
                           " not being of type EGS_KermaApplication!\n");
    app->selectPhotonMFP(*dpmfp);
}

int EGS_KermaApplication::initScoring() {

    EGS_Input *options = input->takeInputItem("scoring options");
    if (options) {

        vector<string> choice;
        choice.push_back("no");
        choice.push_back("yes");
        score_primaries      = options->getInput("score primaries",    choice,0);
        verbose              = options->getInput("verbose",            choice,0);
        is_scatter_correction = options->getInput("scatter correction", choice,1);


        /* Fatal error if deprecated key is present */
        {
            EGS_Float deprecated;
            if (!options->getInput("scoring medium density", deprecated))
                egsFatal("\ninitScoring: 'scoring medium density' is no longer supported.\n"
                         "             Provide 'scoring region volumes' (in cm3) instead.\n");
        }

        //
        // *********** calculation geometries
        //
        vector<EGS_BaseGeometry *> geometries;
        vector<string>      fd_global_gs;
        vector<int *>       cavity_regions;
        vector<int>         n_cavity_regions;
        vector<int>         n_region_groups;
        vector<EGS_Float *> cavity_volumes;
        vector<int>         n_cavity_volumes;
        vector<int *>       excluded_regions;
        vector<int>         n_excluded_regions;
        vector<EGS_AffineTransform *> transformations;
        vector<vector<EGS_Float>>     importance_list;
        EGS_Input *aux;
        EGS_BaseGeometry::setActiveGeometryList(app_index);
        while ((aux = options->takeInputItem("calculation geometry"))) {

            /* Handle deprecated inputs */

            string dummy_name;
            vector<int> dummy_regs;
            EGS_Float dummy_mass;
            int dummy_err = aux->getInput("cavity geometry",dummy_name);
            if (!dummy_err) egsFatal("initScoring: Using deprecated input key 'cavity geometry' \n"
                                         "use 'FD geometry' instead!!!\n\n");
            dummy_err = aux->getInput("cavity regions",dummy_regs);
            if (!dummy_err) egsFatal("initScoring: Using deprecated input key 'cavity regions' \n"
                                         "use 'scoring regions' instead!!!\n\n");
            dummy_err = aux->getInput("cavity mass",dummy_mass);
            if (!dummy_err) egsFatal("initScoring: Using deprecated input key 'cavity mass' \n"
                                         "use 'scoring region volumes' or 'scoring volume' instead!!!\n\n");

            /* Process inputs */

            string gname, cgname;
            int err  = aux->getInput("geometry name",gname);
            int errc = aux->getInput("FD geometry",cgname);
            vector<int> apert;
            int err4 = aux->getInput("excluded regions",apert);
            vector<EGS_Float> cmass;
            int err2 = aux->getInput("scoring region volumes",cmass);

            if (err) egsWarning("initScoring: missing/wrong 'geometry name' "
                                    "input\n");

            if (errc) {
                cgname = "";//Set to empty, i.e., no FD geometry for this
            }

            /* Get scoring regions: expect different input approaches */

            enum Kind {individual, ranges, groups, incremental};
            Kind k = individual;
            int err1 = 0;

            vector<string> reg_inp_key = {"scoring regions",
                                          "scoring region ranges",
                                          "scoring start region",
                                          "incremental scoring regions"
                                         };

            for (int ir_choice = 0; ir_choice < 4; ir_choice++) {
                if (!aux->getInput(reg_inp_key[ir_choice], dummy_regs)) {
                    k = Kind(ir_choice);
                    break;
                }
            }

            vector<int> cav;

            bool mass_per_group = false;

                switch (k) {
                case individual: {
                    // Read entries for individual regions
                    g->getNumberRegions(cavString, cav);
                    g->getLabelRegions(cavString, cav);
                    break;
                }
                case ranges: {
                    // Read pairs of contiguous range of regions
                    vector<int> pairs;
                    g->getNumberRegions(cavString, pairs);
                    g->getLabelRegions(cavString, pairs);

                    if (pairs.size() % 2 == 0) {
                        vector<EGS_Float> le_mass;
                        //User provided one mass value for each group
                        if (pairs.size()/2 == cmass.size()) {
                            le_mass = cmass;
                            cmass.clear();
                            mass_per_group = true;
                        }
                        unsigned int j = 0, valid_pair = 0;
                        while (j < pairs.size()) {
                            int ireg = pairs[j], ereg = pairs[++j];
                            if (ereg > ireg) {
                                for (unsigned i = ireg; i <= ereg; i++) {
                                    cav.push_back(i);
                                    if (mass_per_group) {
                                        cmass.push_back(le_mass[valid_pair]);
                                    }
                                }
                                j++;
                                valid_pair++;
                            }
                            else {
                                egsFatal("initScoring: wrong scoring region range'\n"
                                        " on %d-th pair: %d %d\n",
                                        valid_pair+1,ireg,ereg);
                            }
                        }
                        n_region_groups.push_back(pairs.size());
                    }
                    else {
                        egsFatal("initScoring: Error in 'scoring region ranges' input\n");
                    }
                    break;
                }
                case groups: {
                    vector <int> d_start, d_stop;

                    g->getNumberRegions(cavString, d_start);
                    g->getLabelRegions(cavString, d_start);

                    int err2g = aux->getInput("scoring stop region",cavString);

                    if (!err2g) {
                        g->getNumberRegions(cavString, d_stop);
                        g->getLabelRegions(cavString, d_stop);

                        err1 = 0;
                        if (d_start.size() == d_stop.size()) { // groups of regions
                            vector<EGS_Float> le_mass;
                            //User provided one mass value for each group
                            if (d_start.size() == cmass.size()) {
                                le_mass = cmass;
                                cmass.clear();
                                mass_per_group = true;
                            }
                            int valid_pair = 0;
                            for (int i=0; i<d_start.size(); i++) {
                                int ir = d_start[i], fr = d_stop[i];
                                if (fr > ir) {
                                    for (int ireg=ir; ireg<=fr; ireg++) {
                                        cav.push_back(ireg);
                                        if (mass_per_group) {
                                            cmass.push_back(le_mass[valid_pair]);
                                        }
                                    }
                                    valid_pair++;
                                }
                                else {
                                    egsFatal("initScoring: wrong 'start/stop scoring regions'\n"
                                            " on %d-th triplet: %d %d\n",
                                            valid_pair+1,ir,fr);
                                }
                            }
                            n_region_groups.push_back(d_start.size());
                        }
                        else {
                            egsFatal("initScoring: Mismatch in start and stop"
                                    " scoring region groups !!!\n");
                        }
                    }
                    break;
                }
                case incremental: {
                    // Check if groups of equally spaced regions desired
                    vector<int> triplets;

                    g->getNumberRegions(cavString, triplets);
                    // Turn off sorting of the region list since it's not just regions
                    g->getLabelRegions(cavString, triplets, false);

                    if (triplets.size() % 3 == 0) {
                        vector<EGS_Float> le_mass;
                        //User provided one mass value for each group
                        if (triplets.size()/3 == cmass.size()) {
                            le_mass = cmass;
                            cmass.clear();
                            mass_per_group = true;
                        }
                        unsigned int j = 0, valid_triplet = 0;
                        while (j < triplets.size()) {
                            int ireg = triplets[j],
                                ereg = triplets[++j],
                                dreg = triplets[++j];
                            if (ereg > ireg) {
                                for (unsigned i = ireg; i <= ereg; i = i + dreg) {
                                    cav.push_back(i);
                                    if (mass_per_group) {
                                        cmass.push_back(le_mass[valid_triplet]);
                                    }
                                }
                                j++;
                                valid_triplet++;
                            }
                            else {
                                egsFatal("initScoring: wrong 'incremental scoring regions'\n"
                                        " on %d-th triplet: %d %d %d\n",
                                        valid_triplet+1,ireg,ereg,dreg);
                            }
                        }
                        n_region_groups.push_back(triplets.size());
                        //egsInformation("---> Scoring from region %d to %d in %d regions increments\n",
                        //         triplets[0], triplets[1], triplets[2]);
                    }
                    else {
                        egsFatal("initScoring: missing/wrong "
                                "'incremental scoring regions' input\n"
                                "Expected triplets: ir_min ir_max ir_delta ...\n");
                        err1 = 1;
                    }
                    break;
                }
                default:
                    err1 = 1;
                }
            }

            bool total_volume_only = false;
            if (err2) {// Error reading scoring region volumes
                /* Check for renamed key */
                vector<EGS_Float> old_key_check;
                if (!aux->getInput("scoring region masses", old_key_check))
                    egsFatal("\ninitScoring: 'scoring region masses' is no longer supported.\n"
                             "             Use 'scoring region volumes' (in cm3) instead.\n");
                err2 = aux->getInput("scoring volume",cmass);
                if (err2 || cmass.size() != 1) {
                    egsFatal("initScoring: missing/wrong 'scoring region volumes'\n"
                             "             or 'scoring volume' input\n");
                }
                total_volume_only = true;
            }
            else { // per-region volumes provided
                if (cav.size() != cmass.size()) {
                    if (cmass.size() == 1) {
                        egsWarning("\ninitScoring: Only one volume defined. Assuming same volume for all regions!\n\n");
                        for (int j=1; j<(int)cav.size(); j++) {
                            cmass.push_back(cmass[0]);
                        }
                    }
                    else
                        egsFatal(
                            "\n**************************************************************\n"
                            "initScoring: Aborting due to error in volume input\n"
                            "             Number of volume entries using 'scoring region volumes' must match:\n"
                            "             - Number of scoring regions, OR\n"
                            "             - A single value (same volume for all regions)\n\n"
                            " For total-CV-only scoring use 'scoring volume = V_total'\n"
                            "**************************************************************\n\n");
                }
            }

            if (err || err1) {
                egsWarning("  --> input ignored\n");
            }
            else {
                EGS_BaseGeometry::setActiveGeometryList(app_index);
                EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(gname);
                if (!g) egsWarning("initScoring: no geometry named %s -->"
                                       " input ignored\n",gname.c_str());
                else {
                    int nreg = g->regions();
                    int *regs = new int [cav.size()];
                    EGS_Float *m_g  = new EGS_Float [cmass.size()];
                    int ncav = 0;
                    for (int j=0; j<cav.size(); j++) {
                        if (cav[j] < 0 || cav[j] >= nreg)
                            egsWarning("initScoring: region %d is not within"
                                       " the allowed range of 0...%d -> input"
                                       " ignored\n",cav[j],nreg-1);
                        else {
                            regs[ncav++] = cav[j];
                        }
                    }
                    //Transfer Vector<EGS_Float> to EGS_Float*
                    for (int j=0; j<cmass.size(); j++) {
                        m_g[j] = cmass[j];
                    }
                    if (!ncav) {
                        egsWarning("initScoring: no sensitive regions "
                                   "specified for geometry %s --> input ignored\n",
                                   gname.c_str());
                        delete [] regs;
                    }
                    else {
                        geometries.push_back(g);
                        /* Parse per-region importances (default 1.0).
                         *
                         * Two input styles (mutually exclusive; ranges take priority):
                         *
                         *   importance region ranges = ir_start ir_end I  [ir_start ir_end I ...]
                         *     Triplets applied in order; later triplets override earlier ones
                         *     for overlapping ranges.  ir_start and ir_end are inclusive.
                         *
                         *   region importances = I_0 I_1 ... I_{nreg-1}
                         *     Flat per-region list (legacy; truncated or padded with 1.0).
                         */
                        vector<EGS_Float> imp_vec(nreg, 1.0);
                        vector<EGS_Float> imp_input;
                        if (!aux->getInput("importance region ranges", imp_input)) {
                            if (imp_input.size() % 3 != 0) {
                                egsFatal("initScoring: 'importance region ranges' must "
                                         "contain triplets (ir_start ir_end I_value); "
                                         "got %d values\n", (int)imp_input.size());
                            }
                            for (int t = 0; t < (int)imp_input.size(); t += 3) {
                                int   ir_s = (int)imp_input[t];
                                int   ir_e = (int)imp_input[t+1];
                                EGS_Float Ival = imp_input[t+2];
                                if (ir_s < 0 || ir_e >= nreg || ir_s > ir_e) {
                                    egsFatal("initScoring: 'importance region ranges' "
                                             "triplet %d has invalid range [%d,%d] "
                                             "(geometry has %d regions)\n",
                                             t/3+1, ir_s, ir_e, nreg);
                                }
                                for (int ir = ir_s; ir <= ir_e; ir++)
                                    imp_vec[ir] = max(Ival, kermaEpsilon);
                            }
                        }
                        else if (!aux->getInput("region importances", imp_input)) {
                            int n = min((int)imp_input.size(), nreg);
                            for (int i = 0; i < n; i++)
                                imp_vec[i] = max(imp_input[i], kermaEpsilon);
                        }
                        importance_list.push_back(imp_vec);
                        /*Add FD geometry name (can be empty)*/
                        fd_global_gs.push_back(cgname);
                        n_cavity_regions.push_back(ncav);
                        cavity_regions.push_back(regs);
                        cavity_volumes.push_back(m_g);
                        n_cavity_volumes.push_back(total_volume_only ? 0 : (int)cmass.size());
                        transformations.push_back(
                            EGS_AffineTransform::getTransformation(aux));
                        /* excluded regions */
                        if (!err4 && apert.size() > 0) {
                            int *ap = new int [apert.size()];
                            int nap=0;
                            for (int j=0; j<apert.size(); j++) {
                                if (apert[j] >= 0 && apert[j] < nreg) {
                                    ap[nap++] = apert[j];
                                }
                                else {
                                    egsFatal("\n\n*** Excluded region %d is\n"
                                             " outside the allowed range of  \n"
                                             " 0...%d  \n"
                                             " This is a fatal error\n\n",
                                             apert[j],nreg-1);
                                }
                            }
                            n_excluded_regions.push_back(nap);
                            excluded_regions.push_back(ap);
                        }
                        else {
                            excluded_regions.push_back(0);
                            n_excluded_regions.push_back(0);
                        }
                    }
                }
            }
            delete aux;
        }
        ngeom = geometries.size();
        if (!ngeom) {
            egsWarning("initScoring: no calculation geometries defined\n");
            return 1;
        }
        region_importance = importance_list;
        geoms        = new EGS_BaseGeometry* [ngeom];
        fd_geoms     = new EGS_BaseGeometry* [ngeom];
        is_sensitive = new bool* [ngeom];
        is_excluded  = new bool* [ngeom];
        volume_cv    = new EGS_Float[ngeom];
        n_scoring_r  = new int[ngeom];
        active_med   = new int[ngeom];
        volume       = new EGS_Float* [ngeom];
        kerma      = new EGS_ScoringArray(ngeom);
        kerma_r    = new EGS_ScoringArray* [ngeom];
        kerma_p    = new EGS_ScoringArray* [ngeom];
        scg_kp     = new double* [ngeom];
        transforms = new EGS_AffineTransform* [ngeom];

        max_sc_reg = -1, active_reg = INT_MAX;

        for (int j=0; j<ngeom; j++) {
            geoms[j] = geometries[j]; //geoms[j]->ref();
            if (!fd_global_gs[j].empty()) {
                EGS_BaseGeometry::setActiveGeometryList(app_index);
                fd_geoms[j] =  EGS_BaseGeometry::getGeometry(fd_global_gs[j]);
            }
            else {
                fd_geoms[j] = 0;
            }
            transforms[j] = transformations[j];
            int nreg = geoms[j]->regions();
            is_sensitive[j] = new bool [nreg];
            is_excluded[j]  = new bool [nreg];
            int i;
            /* Initialize volumes */
            if (n_cavity_volumes[j] > 0) {
                volume[j]  = new EGS_Float [nreg];
                kerma_r[j] = new EGS_ScoringArray(nreg);
                if (score_primaries) {
                   kerma_p[j]  = new EGS_ScoringArray(nreg);
                   scg_kp[j]   = new double[nreg]();
                }
                else {
                   kerma_p[j] = 0;
                   scg_kp[j]  = 0;
                }
                for (i=0; i<nreg; i++) {
                    volume[j][i] = -1.0;
                }
                volume_cv[j] = 0;
            }
            else {
                volume_cv[j] = cavity_volumes[j][0];
                volume[j]    = 0;
                kerma_r[j]   = 0;
                kerma_p[j]   = 0;
                scg_kp[j]    = 0;
            }
            /* Initialize sensitive and exclude regions */
            for (i=0; i<nreg; i++) {
                is_sensitive[j][i] = false;
                is_excluded[j][i]  = false;
            }
            int imed = -999;
            for (i=0; i<n_cavity_regions[j]; i++) {
                int ireg = cavity_regions[j][i];
                is_sensitive[j][ireg] = true;
                if (imed == -999) {
                    imed = geoms[j]->medium(ireg);
                }
                else {
                    int imed1 = geoms[j]->medium(ireg);
                    if (imed1 != imed)
                        egsWarning(
                            "initScoring: different "
                            "medium %d in region %d compared to medium %d in "
                            "region %d. Hope you know what you are doing\n",
                            imed1,ireg,imed,cavity_regions[j][0]);
                }
                if (volume[j]) {
                    volume[j][ireg]  = cavity_volumes[j][i];
                    volume_cv[j]    += cavity_volumes[j][i];
                }
                //Find largest scoring region in all geometries
                if (ireg > max_sc_reg) {
                    max_sc_reg = ireg;
                }
                if (ireg < active_reg) {
                    active_reg = ireg;
                }
            }
            active_med[j] = imed;

            n_scoring_r[j] = n_cavity_regions[j];
            delete [] cavity_regions[j];
            delete [] cavity_volumes[j];

            if (!n_excluded_regions.empty()) {
                vector<int> ir_sensitive_excluded;
                for (i=0; i<n_excluded_regions[j]; i++) {
                    int areg = excluded_regions[j][i];
                    /* is_sensitive takes priority */
                    if (is_sensitive[j][areg]) {
                        is_excluded[j][areg] = false;
                        ir_sensitive_excluded.push_back(areg);
                    }
                    else {
                        is_excluded[j][areg] = true;
                    }
                }

                if (ir_sensitive_excluded.size()) {
                    egsWarning(
                        "\n*******************\n"
                        "Error(initScoring):\n"
                        "*******************\n"
                        "Regions defined as sensitive and excluded in geometry %s:\n\n",
                        geoms[j]->getName().c_str());
                    // Loop through the vector and print 25 elements per line
                    for (size_t i = 0; i < ir_sensitive_excluded.size(); ++i) {
                        cout << ir_sensitive_excluded[i] << " ";
                        if ((i + 1) % 25 == 0) { // New line after every 25th element
                            cout << endl;
                        }
                    }
                    // Ensure the output ends with a newline if the last line has fewer than 25 elements
                    if (ir_sensitive_excluded.size() % 25 != 0) {
                        cout << endl;
                    }
                    egsFatal(
                        "\nalthough in the code preference is given to sensitive regions,"
                        "\nwe have opted for aborting to avoid unintended consequences\n\n");
                }

                delete [] excluded_regions[j];
            }
        }

        vector<int> cor1, cor2;
        while ((aux = options->takeInputItem("correlated geometries"))) {
            vector<string> gnames;
            int err = aux->getInput("correlated geometries",gnames);
            if (!err && gnames.size() == 2) {
                int j1, j2;
                for (j1=0; j1<ngeom; j1++)
                    if (gnames[0] == geoms[j1]->getName()) {
                        break;
                    }
                for (j2=0; j2<ngeom; j2++)
                    if (gnames[1] == geoms[j2]->getName()) {
                        break;
                    }
                if (j1 < ngeom && j2 < ngeom) {
                    cor1.push_back(j1);
                    cor2.push_back(j2);
                }
            }
        }
        if (cor1.size() > 0) {
            ncg = cor1.size();
            gind1 = new int [ncg];
            gind2 = new int [ncg];
            scg = new double [ncg];
            for (int j=0; j<ncg; j++) {
                scg[j] = 0;
                gind1[j] = cor1[j];
                gind2[j] = cor2[j];
            }
        }

        /*********************************************
         Request integral fluence scoring explicitely
        **********************************************/
        score_int_flu  = options->getInput("score integral fluence", choice,0);

        if (score_int_flu) {
            // Integral fluence array
            flugT = new EGS_ScoringArray* [ngeom];
            for (int j=0; j<ngeom; j++) {
                flugT[j] = new EGS_ScoringArray(geoms[j]->regions());
            }
        }

        vector<string> diff_f_key = {"fluence scoring",
                                     "differential fluence scoring"
                                    };
        for (size_t i = 0; i < diff_f_key.size(); i++) {
            aux = options->takeInputItem(diff_f_key[i]);
            if (aux) {
                break;
            }
        }
        /***************************************************
         If input block found, score differential fluence.
         ***************************************************/
        if (aux) {
            EGS_Float flu_Emin, flu_Emax;
            int er1 = aux->getInput("minimum energy",flu_Emin);
            int er2 = aux->getInput("maximum energy",flu_Emax);
            int er3 = aux->getInput("number of bins",flu_nbin);
            vector<string> scale;
            scale.push_back("linear");
            scale.push_back("logarithmic");
            flu_s = aux->getInput("scale",scale,0);
            /* Checks to ensure no scoring outside array bounds */
            /*            EGS_Float Emax = source ? source->getEmax() : 0;
                        //egsInformation("\n=> Emax = %g MeV\n\n",Emax);
                        if ( flu_Emax <= Emax ) {
                           flu_Emax = Emax + 2*(flu_Emax - flu_Emin)/flu_nbin;
                           flu_nbin += 2;
                        }*/
            if (!er1 && !er2 && !er3) {
                flug  = new EGS_ScoringArray * [ngeom];
                for (int j=0; j<ngeom; j++) {
                    flug[j] = new EGS_ScoringArray(flu_nbin);
                }
                if (flu_s == 0) {
                    flu_xmin = flu_Emin;
                    flu_xmax = flu_Emax;
                }
                else {
                    flu_xmin = log(flu_Emin);
                    flu_xmax = log(flu_Emax);
                }
                flu_a = flu_nbin;
                flu_a /= (flu_xmax - flu_xmin);
                flu_b = -flu_xmin*flu_a;
            }
            else {
                egsInformation("\n\n******* Missing differential fluence inputs"
                               " errors: %d %d %d\n",er1,er2,er3);
                egsInformation("            => Integral fluence scoring ONLY\n\n");
            }
            // Integral fluence array
            flugT = new EGS_ScoringArray* [ngeom];
            for (int j=0; j<ngeom; j++) {
                flugT[j] = new EGS_ScoringArray(geoms[j]->regions());
            }

            delete aux;
        }

        string emuen_file;
        int errKmuen = options->getInput("emuen file", emuen_file);
        if (errKmuen) {
            // Handle legacy option
            errKmuen = options->getInput("muen file", emuen_file);
            if (errKmuen)
                egsFatal(
                    "\n\n***  Wrong/missing 'emuen file' input for a "
                    "Kerma calculation\n    This is a fatal error\n\n");
        }

        emuen_file = egsExpandPath(emuen_file);

        ifstream muen_data(emuen_file.c_str());
        if (!muen_data) {
            egsFatal(
                "\n\n***  Failed to open emuen file %s\n"
                "     This is a fatal error\n", emuen_file.c_str());
        }
        else {
            egsInformation(
                "\n\n=============== Kerma Scoring ===============\n"
                "E*muen/rho file: %s\n"
                "=============================================\n\n",
                emuen_file.c_str());
        }
        int ndat;
        muen_data >> ndat;
        if (ndat < 2 || muen_data.fail()) egsFatal(
                "\n\n*** Failed to read emuen data file\n");
        EGS_Float *xmuen = new EGS_Float [ndat];
        EGS_Float *fmuen = new EGS_Float [ndat];
        for (int j=0; j<ndat; j++) {
            muen_data >> xmuen[j] >> fmuen[j];
        }
        if (muen_data.fail()) egsFatal(
                "\n\n*** Failed to read emuen data file\n");
        E_Muen_Rho = new EGS_Interpolator(ndat,log(xmuen[0]),
                                          log(xmuen[ndat-1]),fmuen);
        delete [] xmuen;
        delete [] fmuen;
        // Global FD definition
        string fd_global_g;
        int errGFDgeom = options->getInput("Default FD geometry",fd_global_g);
        if (!errGFDgeom) {
            EGS_BaseGeometry::setActiveGeometryList(app_index);
            fd_geom = EGS_BaseGeometry::getGeometry(fd_global_g);
            if (fd_geom) {
                // Use global FD geometry for calc geom without one
                for (int i = 0; i < ngeom; i++) {
                    if (!fd_geoms[i]) {
                        fd_geoms[i] = fd_geom;
                    }
                }
            }
        }
        else {
            errGFDgeom = options->getInput("cavity geometry",fd_global_g);
            if (!errGFDgeom) {
                egsFatal("Using deprecated input key 'cavity geometry' use 'Default FD geometry' instead!!!");
            }
        }

        delete options;
    }
    else {
        egsWarning("\n\n*********** no 'scoring options' input *********\n\n");
        return 2;
    }

    /***************************************************/
    /* Ausgab calls after photon interactions to mark  */
    /* scattered photons.                              */
    /*                                                 */
    /* NOTE: Primary particles defined as particles    */
    /*        that suffer any type of interaction.     */
    /***************************************************/
    int call;
    for(call=BeforeTransport; call<UnknownCall; ++call)
        setAusgabCall((AusgabCall)call,false);
    setAusgabCall(BeforeTransport, true);
    setAusgabCall(AfterPhoto,   true);
    setAusgabCall(AfterRayleigh,true);
    setAusgabCall(AfterCompton, true);
    setAusgabCall(AfterPair, true);

    /* Enable AfterTransport only when importance VRT is active */
    imp_active = false;
    for (int j = 0; j < ngeom && !imp_active; j++)
        for (int ir = 0; ir < (int)region_importance[j].size() && !imp_active; ir++)
            if (fabs(region_importance[j][ir] - 1.0) > 1e-10)
                imp_active = true;

    if (imp_active)
        setAusgabCall(AfterTransport, true);

    return 0;
}

#define REGIONS_ENTRIES 100
#define REGIONS_PER_LINE 25
#define GROUPS_PER_LINE 10
void EGS_KermaApplication::outputSensitiveRegions(const int &igeom, const bool *isScoring) {

    int nsensitive = 0, nreg = geoms[igeom]->regions(), max_reg = 0;
    for (int i = 0; i < nreg; i++) {
        if (isScoring[i]) {
            nsensitive++;
            max_reg = i;
        }
    }
    //egsInformation("---> There are %d scoring regions in geometry %s !\n",
    //                nsensitive, geoms[igeom]->getName().c_str());

    char buf[128];
    string scoring_str;

    // Report scoring regions in the geometry.
    if (nsensitive == nreg) {
        scoring_str = "ALL\n";
    }
    else {
        scoring_str = "\n     ";
        int start = 0, stop = 0, k = 0, entries = 0, groups = 0;
        bool line_ended;
        /* List up to 100 scoring groups or regions */
        while (k < nreg && entries < REGIONS_ENTRIES) {
            line_ended = false;
            if (isScoring[k]) {
                start = k;
                entries++;
                while (isScoring[k] && k < nreg) {
                    k++;
                }

                stop = k-1;

                if (start < stop) {
                    groups++;
                    if (groups % GROUPS_PER_LINE) {
                        sprintf(buf,"%d-%d ",start,stop);
                    }
                    else {
                        sprintf(buf,"%d-%d\n     ",start,stop);
                    }
                }
                else if (k % REGIONS_PER_LINE) {
                    sprintf(buf," %d",start);
                }
                else {
                    sprintf(buf," %d\n     ",start);
                    line_ended = true;
                }

                if (entries == REGIONS_ENTRIES) {
                    sprintf(buf,"... %d\n",max_reg);
                    line_ended = true;
                }
                scoring_str += buf;
            }
            k++;
        }
        if (!line_ended) {
            scoring_str += "\n";
        }
    }

    egsInformation("%s",scoring_str.c_str());

}

void EGS_KermaApplication::describeSimulation() {

    EGS_AdvancedApplication::describeSimulation();

    egsInformation("**********************************************\n"
                   "   Volumetric Track-length Kerma estimation \n"
                   "**********************************************\n\n");

    for (int j=0; j<ngeom; j++) {
        egsInformation("Calculation geometry: %s\n",
                       geoms[j]->getName().c_str());
        geoms[j]->printInfo();

        //"     including those scattered inside the geometry.\n");
        //"     Fluence is equivalent to FLURZ total fluence!\n");
        if (active_med[j] >= 0)
           egsInformation("     Sensitive regions in %s :",
                          getMediumName(active_med[j]));
        else
           egsInformation("     Sensitive regions in vacuum :");
        if (active_med[j] >= 0)
           egsInformation("     Sensitive regions in %s :",
                          getMediumName(active_med[j]));
        else
           egsInformation("     Sensitive regions in vacuum :");
        outputSensitiveRegions(j,is_sensitive[j]);

        if (kerma_r[j]) {
            egsInformation("     Scoring kerma in %d regions\n",n_scoring_r[j]);
            egsInformation("     Scoring kerma in %d regions\n",n_scoring_r[j]);
        }
        else {
            egsInformation("     Scoring in whole scoring volume\n");
        }

        if (kerma_p[j]) {
            if (is_scatter_correction)
                egsInformation("     Scoring primary kerma in %d regions\n", n_scoring_r[j]);
            else
                egsInformation("     Scoring scatter kerma in %d regions\n", n_scoring_r[j]);
        }

        if (kerma_p[j]) {
            if (is_scatter_correction)
                egsInformation("     Scoring primary kerma in %d regions\n", n_scoring_r[j]);
            else
                egsInformation("     Scoring scatter kerma in %d regions\n", n_scoring_r[j]);
        }

        egsInformation("     Exclude contributions from photons entering regions : ");
        int nexcl = 0;
        for (int i = 0; i < geoms[j]->regions(); i++) {
            if (is_excluded[j][i]) {
                egsInformation(" %d",i);
                nexcl++;
            }
        }
        if (!nexcl) {
            egsInformation(" NONE");
        }
        egsInformation("\n\n");
    }

    egsInformation("===========================================================\n"
                   " Variance reduction\n"
                   "===========================================================\n\n");

    bool fd_active = false;
    for (int j = 0; j < ngeom && !fd_active; j++)
        if (fd_geoms[j]) fd_active = true;

    if (fd_active) {
        egsInformation(" Forced detection (FD):        ON\n");
        for (int j = 0; j < ngeom; j++) {
            if (fd_geoms[j])
                egsInformation("   %-30s -> %s\n",
                               geoms[j]->getName().c_str(),
                               fd_geoms[j]->getName().c_str());
            else
                egsInformation("   %-30s -> (none, track-length only)\n",
                               geoms[j]->getName().c_str());
        }
    }
    else {
        egsInformation(" Forced detection (FD):        OFF\n");
    }
    egsInformation("\n");

    bool imp_active = false;
    for (int j = 0; j < ngeom && !imp_active; j++)
        for (int ir = 0; ir < (int)region_importance[j].size() && !imp_active; ir++)
            if (fabs(region_importance[j][ir] - 1.0) > 1e-10)
                imp_active = true;

    if (imp_active) {
        egsInformation(" Geometry importance sampling: ON\n");
        for (int j = 0; j < ngeom; j++) {
            EGS_Float I_min = region_importance[j][0],
                      I_max = region_importance[j][0];
            for (int ir = 1; ir < (int)region_importance[j].size(); ir++) {
                EGS_Float I = region_importance[j][ir];
                if (I < I_min) I_min = I;
                if (I > I_max) I_max = I;
            }
            egsInformation("  %-30s  %d regions, importances [%.4g, %.4g]\n",
                           geoms[j]->getName().c_str(),
                           (int)region_importance[j].size(),
                           I_min, I_max);
        }
    }
    else {
        egsInformation(" Geometry importance sampling: OFF\n");
    }
    egsInformation("\n\n");

    egsInformation("===========================================================\n"
                   "\nFluence scoring inputs\n"
                   "===========================================================\n\n");
    vector<string> scale;
    scale.push_back("linear");
    scale.push_back("logarithmic");

    if (flugT && flug) {
        egsInformation("---> Scoring differential (%s) and integral fluence\n", scale[flu_s].c_str());
    }
    else if (flugT) {
        egsInformation("---> Scoring integral fluence\n");
    }
    else if (flug) {
        egsInformation("---> Scoring differential (%s) fluence\n", scale[flu_s].c_str());
    }
    else {
        egsInformation("---> No fluence scoring requested\n");
    }

    egsInformation("\n");

    if (score_primaries) {
        egsInformation(" Correlated K/Kpri scoring:    ON\n");
        if (is_scatter_correction)
            egsInformation("   Scatter correction mode: score Kpri (latch=0), K/Kpri = K/Kpri\n"
                           "   Sum(K*Kpri) tracked per region for correlated variance\n");
        else
            egsInformation("   Scatter dominant mode:   score Kscat (latch!=0), K/Kpri = K/(K-Kscat)\n"
                           "   Sum(K*Kscat) tracked per region for correlated variance\n");
    }
    else {
        egsInformation(" Correlated K/Kpri scoring:    OFF\n");
    }
    egsInformation("\n");
}

extern "C" {
    APP_EXPORT shared_ptr<EGS_InputStruct> getAppSpecificInputs() {
        shared_ptr<EGS_InputStruct> appInput = make_shared<EGS_InputStruct>();

        shared_ptr<EGS_BlockInput> scoreBlock = appInput->addBlockInput("scoring options");
        scoreBlock->setAppName("egs_kerma");
        shared_ptr<EGS_BlockInput> calcBlock = scoreBlock->addBlockInput("calculation geometry");
        calcBlock->addSingleInput("geometry name", true, "The name of the geometry to use as the simulation geometry.");

        auto regPtr = calcBlock->addSingleInput("scoring regions", false, "A list of the regions to score in.");
        auto regRangePtr = calcBlock->addSingleInput("scoring region ranges", false, "A list of pairs of regions, defining inclusive ranges to score in.");
        auto regStartPtr = calcBlock->addSingleInput("scoring start region", false, "A list of regions to start scoring in, paired with corresponding 'scoring stop region' inputs to create ranges.");
        auto regStopPtr = calcBlock->addSingleInput("scoring stop region", false, "A list of regions to stop scoring in, paired with corresponding 'scoring start region' inputs to create ranges.");
        auto regIncrPtr = calcBlock->addSingleInput("incremental scoring regions", false, "A list of triplets: the start region, the stop region, and the region step size (i.e. ir_min ir_max ir_delta). This creates ranges of regions with steps between each included region.");
        regPtr->addDependency(regRangePtr, "", true);
        regPtr->addDependency(regStartPtr, "", true);
        regPtr->addDependency(regStopPtr, "", true);
        regPtr->addDependency(regIncrPtr, "", true);
        regRangePtr->addDependency(regPtr, "", true);
        regRangePtr->addDependency(regStartPtr, "", true);
        regRangePtr->addDependency(regStopPtr, "", true);
        regRangePtr->addDependency(regIncrPtr, "", true);
        regStartPtr->addDependency(regPtr, "", true);
        regStartPtr->addDependency(regRangePtr, "", true);
        regStartPtr->addDependency(regStopPtr, "", false);
        regStartPtr->addDependency(regIncrPtr, "", true);
        regStopPtr->addDependency(regPtr, "", true);
        regStopPtr->addDependency(regRangePtr, "", true);
        regStopPtr->addDependency(regStartPtr, "", false);
        regStopPtr->addDependency(regIncrPtr, "", true);
        regIncrPtr->addDependency(regPtr, "", true);
        regIncrPtr->addDependency(regRangePtr, "", true);
        regIncrPtr->addDependency(regStartPtr, "", true);
        regIncrPtr->addDependency(regStopPtr, "", true);

        auto regMassPtr = calcBlock->addSingleInput("scoring region volumes", false, "A list of the volumes in cm3 for each scoring region.");
        auto volMassPtr = calcBlock->addSingleInput("scoring volume", false, "The total volume in cm3 of the scoring volume.");
        regMassPtr->addDependency(volMassPtr, "", true);
        volMassPtr->addDependency(regMassPtr, "", true);
        calcBlock->addSingleInput("excluded regions", false, "Exclude histories that have interacted in these regions.");
        calcBlock->addSingleInput("FD geometry", false, "The name of a geometry to be used for forced detection.");

        scoreBlock->addSingleInput("correlated geometries", false, "Two geometry names where the ratios between the output values should be calculated (provides better uncertainty estimate). May repeat this input multiple times.");

        shared_ptr<EGS_BlockInput> fluBlock = scoreBlock->addBlockInput("fluence scoring");
        fluBlock->addSingleInput("minimum energy", false, "");
        fluBlock->addSingleInput("maximum energy", false, "");
        fluBlock->addSingleInput("number of bins", false, "");
        fluBlock->addSingleInput("scale", false, "linear or logarithmic", {"linear", "logarithmic"});

        scoreBlock->addSingleInput("muen file", false, "");
        scoreBlock->addSingleInput("Default FD geometry", false, "");
        return appInput;
    }

    APP_EXPORT string getAppSpecificExample() {
        string example;
        example = {
        R"(
:start scoring options:

    ### use the same geometry under two different names, for easier bookeeping
    :start calculation geometry:
        geometry name         = sphere_in_room_no_wall
        scoring regions       = 2
        excluded regions      = 0     # exclude contribution from these regions
        scoring region volumes = 523.7427 # volume in cm3 for each scoring region
        #scoring volume        = 523.7427 # alternatively: volume of whole scoring volume
    :stop calculation geometry:

    :start calculation geometry:
        geometry name         = sphere_in_room_all
        scoring regions       = 2
        scoring region volumes = 523.7427 # volume in cm3 for each region
        #scoring volume        = 523.7427 # volume in cm3 of whole scoring volume
    :stop calculation geometry:

    ### ratio estimates wall contribution to air sphere
    correlated geometries = sphere_in_room_all  sphere_in_room_no_wall

    ### fluence scoring requested (common to all calculation geometries)
    :start fluence scoring:
        minimum energy = 0.001
        maximum energy = 0.040
        number of bins = 40
        scale          = linear
    :stop fluence scoring:

    ### E*muen file (could also be E*mutr): absolute or relative file path
    ### Use absolute path when submitting parallel jobs!!!
    emuen file = $EGS_HOME/egs_kerma/emuen_icru90_1.5MeV.data

    ### geometry for forced-detection (if omitted, score ONLY when reaching scoring region)
    Default FD geometry = sphere

:stop scoring options:
)"};
        return example;
    }
}

extern "C" {
    APP_EXPORT shared_ptr<EGS_InputStruct> getAppSpecificInputs() {
        shared_ptr<EGS_InputStruct> appInput = make_shared<EGS_InputStruct>();

        shared_ptr<EGS_BlockInput> scoreBlock = appInput->addBlockInput("scoring options");
        scoreBlock->setAppName("egs_kerma");
        shared_ptr<EGS_BlockInput> calcBlock = scoreBlock->addBlockInput("calculation geometry");
        calcBlock->addSingleInput("geometry name", true, "The name of the geometry to use as the simulation geometry.");

        auto regPtr = calcBlock->addSingleInput("scoring regions", false, "A list of the regions to score in.");
        auto regRangePtr = calcBlock->addSingleInput("scoring region ranges", false, "A list of pairs of regions, defining inclusive ranges to score in.");
        auto regStartPtr = calcBlock->addSingleInput("scoring start region", false, "A list of regions to start scoring in, paired with corresponding 'scoring stop region' inputs to create ranges.");
        auto regStopPtr = calcBlock->addSingleInput("scoring stop region", false, "A list of regions to stop scoring in, paired with corresponding 'scoring start region' inputs to create ranges.");
        auto regIncrPtr = calcBlock->addSingleInput("incremental scoring regions", false, "A list of triplets: the start region, the stop region, and the region step size (i.e. ir_min ir_max ir_delta). This creates ranges of regions with steps between each included region.");
        regPtr->addDependency(regRangePtr, "", true);
        regPtr->addDependency(regStartPtr, "", true);
        regPtr->addDependency(regStopPtr, "", true);
        regPtr->addDependency(regIncrPtr, "", true);
        regRangePtr->addDependency(regPtr, "", true);
        regRangePtr->addDependency(regStartPtr, "", true);
        regRangePtr->addDependency(regStopPtr, "", true);
        regRangePtr->addDependency(regIncrPtr, "", true);
        regStartPtr->addDependency(regPtr, "", true);
        regStartPtr->addDependency(regRangePtr, "", true);
        regStartPtr->addDependency(regStopPtr, "", false);
        regStartPtr->addDependency(regIncrPtr, "", true);
        regStopPtr->addDependency(regPtr, "", true);
        regStopPtr->addDependency(regRangePtr, "", true);
        regStopPtr->addDependency(regStartPtr, "", false);
        regStopPtr->addDependency(regIncrPtr, "", true);
        regIncrPtr->addDependency(regPtr, "", true);
        regIncrPtr->addDependency(regRangePtr, "", true);
        regIncrPtr->addDependency(regStartPtr, "", true);
        regIncrPtr->addDependency(regStopPtr, "", true);

        auto regMassPtr = calcBlock->addSingleInput("scoring region volumes", false, "A list of the volumes in cm3 for each scoring region.");
        auto volMassPtr = calcBlock->addSingleInput("scoring volume", false, "The total volume in cm3 of the scoring volume.");
        regMassPtr->addDependency(volMassPtr, "", true);
        volMassPtr->addDependency(regMassPtr, "", true);
        calcBlock->addSingleInput("excluded regions", false, "Exclude histories that have interacted in these regions.");
        calcBlock->addSingleInput("FD geometry", false, "The name of a geometry to be used for forced detection.");

        scoreBlock->addSingleInput("correlated geometries", false, "Two geometry names where the ratios between the output values should be calculated (provides better uncertainty estimate). May repeat this input multiple times.");

        shared_ptr<EGS_BlockInput> fluBlock = scoreBlock->addBlockInput("fluence scoring");
        fluBlock->addSingleInput("minimum energy", false, "");
        fluBlock->addSingleInput("maximum energy", false, "");
        fluBlock->addSingleInput("number of bins", false, "");
        fluBlock->addSingleInput("scale", false, "linear or logarithmic", {"linear", "logarithmic"});

        scoreBlock->addSingleInput("muen file", false, "");
        scoreBlock->addSingleInput("Default FD geometry", false, "");
        return appInput;
    }

    APP_EXPORT string getAppSpecificExample() {
        string example;
        example = {
        R"(
:start scoring options:

    ### use the same geometry under two different names, for easier bookeeping
    :start calculation geometry:
        geometry name         = sphere_in_room_no_wall
        scoring regions       = 2
        excluded regions      = 0     # exclude contribution from these regions
        scoring region volumes = 523.7427 # volume in cm3 for each scoring region
        #scoring volume        = 523.7427 # alternatively: volume of whole scoring volume
    :stop calculation geometry:

    :start calculation geometry:
        geometry name         = sphere_in_room_all
        scoring regions       = 2
        scoring region volumes = 523.7427 # volume in cm3 for each region
        #scoring volume        = 523.7427 # volume in cm3 of whole scoring volume
    :stop calculation geometry:

    ### ratio estimates wall contribution to air sphere
    correlated geometries = sphere_in_room_all  sphere_in_room_no_wall

    ### fluence scoring requested (common to all calculation geometries)
    :start fluence scoring:
        minimum energy = 0.001
        maximum energy = 0.040
        number of bins = 40
        scale          = linear
    :stop fluence scoring:

    ### E*muen file (could also be E*mutr): absolute or relative file path
    ### Use absolute path when submitting parallel jobs!!!
    emuen file = $EGS_HOME/egs_kerma/emuen_icru90_1.5MeV.data

    ### geometry for forced-detection (if omitted, score ONLY when reaching scoring region)
    Default FD geometry = sphere

:stop scoring options:
)"};
        return example;
    }
}

#ifdef BUILD_APP_LIB
APP_LIB(EGS_KermaApplication);
#else
APP_MAIN(EGS_KermaApplication);
#endif
// int main(int argc, char **argv) {
//
//     EGS_KermaApplication app(argc,argv);
//     int err = app.initSimulation();
//     if( err ) return err;
//     err = app.runSimulation();
//     if( err < 0 ) return err;
//     return app.finishSimulation();
//
// }
