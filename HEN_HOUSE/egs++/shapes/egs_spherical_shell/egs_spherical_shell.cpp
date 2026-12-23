/*
###############################################################################
#
#  EGSnrc egs++ spherical shell shape
#  Copyright (C) 2016 Randle E. P. Taylor, Rowan M. Thomson,
#  Marc J. P. Chamberland, D. W. O. Rogers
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
#  Author:          Randle Taylor, 2016
#
#  Contributors:    Marc Chamberland
#                   Rowan Thomson
#                   Dave Rogers
#                   Hannah Gallop
#
###############################################################################
#
#  egs_spherical_shell was developed for the Carleton Laboratory for
#  Radiotherapy Physics.
#
###############################################################################
*/


/*! \file egs_spherical_shell.cpp
    \brief a spherical shell shape
    \author Randle Taylor (randle.taylor@gmail.com)
*/

#include "egs_spherical_shell.h"
#include "egs_input.h"
#include "egs_functions.h"

static bool EGS_SPHERICAL_SHELL_LOCAL inputSet = false;
static shared_ptr<EGS_BlockInput> EGS_SPHERICAL_SHELL_LOCAL shapeBlockInput = make_shared<EGS_BlockInput>("shape");

EGS_SphericalShellShape::EGS_SphericalShellShape(EGS_Float ri, EGS_Float ro, int hemisph, EGS_Float halfangle, const EGS_Vector &Xo,
        const string &Name,EGS_ObjectFactory *f) :
    EGS_BaseShape(Name, f), r_inner(ri), r_outer(ro), hemisphere(hemisph), half_angle(halfangle), xo(Xo) {
    otype = "sphericalShell";
    if (half_angle < 0) {
        sgn = -1;
        half_angle = fabs(half_angle);
    }
    else {
        sgn = 1;
    }
};


/*! \brief Returns a random point within the spherical shell. */
EGS_Vector EGS_SphericalShellShape::getPoint(EGS_RandomGenerator *rndm) {

    EGS_Float rnd1 = rndm->getUniform();
    EGS_Float rnd2 = rndm->getUniform();

    EGS_Float rad = r_inner + (r_outer - r_inner)*pow(rnd1, 1/3.);

    EGS_Float cos_max, cos_min;
    EGS_Float cos_th;

    if (fabs(half_angle) < 1E-4) {
        cos_th = 2*rnd2 -1;
    }
    else {
        /* conical section */
        cos_min = cos(half_angle);
        cos_th = cos_min + rnd2*(1 - cos_min);
        rad *= sgn;
    }

    EGS_Float sin_th = sqrt(1-cos_th*cos_th);

    EGS_Float cos_phi, sin_phi;
    rndm->getAzimuth(cos_phi, sin_phi);

    EGS_Float x = rad*sin_th*cos_phi;
    EGS_Float y = rad*sin_th*sin_phi;
    EGS_Float z = rad*cos_th;

    if (hemisphere != 0) {
        z = hemisphere*fabs(z);
    }

    return xo + EGS_Vector(x, y, z);

};


bool EGS_SphericalShellShape::entersCone(const EGS_Vector &x,
        const EGS_Vector &u, EGS_Float t0, EGS_Float t1) const {

    // A point p is within the cone if s*p.z > c*|p|. The tip of the cone does not
    // count, also with rounding errors.
    EGS_Float tol = epsilon*r_outer;
    EGS_Float s = hemisphere ? hemisphere : sgn;
    EGS_Float c = hemisphere ? 0 : cos(half_angle);

    EGS_Vector p0(x+u*t0), p1(x+u*t1);
    if (s*p0.z > c*p0.length()+tol || s*p1.z > c*p1.length()+tol) {
        return true;
    }
    if (c <= 0) {
        return false; // the outside of the cone is convex
    }

    // Both ends are outside. Does the ray cross the cone in between?
    EGS_Float A = u.z*u.z - c*c, B = x.z*u.z - c*c*(x*u),
              C = x.z*x.z - c*c*x.length2(), D = B*B - A*C;
    if (D <= 0 || A == 0) {
        return false;
    }
    D = sqrt(D);
    EGS_Float t[2] = {(-B-D)/A,(-B+D)/A};
    for (int j=0; j<2; j++) {
        if (t[j] > t0 && t[j] < t1 && s*(x.z+u.z*t[j]) > 0) {
            return true;
        }
    }
    return false;
}

bool EGS_SphericalShellShape::hitsShell(const EGS_Vector &x,
                                        const EGS_Vector &u) const {

    // the part of the ray in the outer sphere
    EGS_Float B = x*u, C = x.length2(), D = B*B - C + r_outer*r_outer;
    if (D <= 0) {
        return false;
    }
    D = sqrt(D);
    EGS_Float t0 = max((EGS_Float)0,-B-D), t1 = -B+D;
    if (t1 <= t0) {
        return false;
    }

    // without the part in the inner sphere
    D = B*B - C + r_inner*r_inner;
    if (D <= 0) {
        return entersCone(x,u,t0,t1);
    }
    D = sqrt(D);
    EGS_Float ti0 = -B-D, ti1 = max((EGS_Float)0,-B+D);
    return (ti0 >= t0 && entersCone(x,u,t0,ti0)) || entersCone(x,u,ti1,t1);
}

void EGS_SphericalShellShape::getPointSourceDirection(const EGS_Vector &Xo,
        EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
    // position with respect to the midpoint
    EGS_Vector xo = (T ? Xo*(*T) : Xo) - this->xo;
    // getPoint() takes a smaller half angle as no limit
    bool is_limited = hemisphere != 0 || half_angle >= 1E-4;
    EGS_Float cos_min = hemisphere ? 0 : cos(half_angle);
    // the part within the hemisphere or the half angle is convex
    bool is_convex = is_limited && cos_min >= 0;
    if (!is_convex) {
        cos_min = -1;
    }
    EGS_Float sin_max = is_convex ? sqrt(1-cos_min*cos_min) : 0;
    bool is_down = is_limited && (hemisphere ? hemisphere : sgn) < 0;
    // Areas of the sphere and of the cone where it ends, over pi*r_outer^2. The
    // cone is left out if a direction from xo can not leave the shell there.
    EGS_Float a_sphere = 2*(1-cos_min), a_cone = 0;
    if (cos_min*sqrt(xo.x*xo.x+xo.y*xo.y)+sin_max*(is_down ? -xo.z : xo.z) >
            epsilon*r_outer) {
        a_cone = sin_max;
    }

    EGS_Vector x, n;  // point with respect to the midpoint, normal
    EGS_Float cphi, sphi;
    if (a_cone == 0 || rndm->getUniform()*(a_sphere+a_cone) < a_sphere) {
        EGS_Float cost = cos_min + (1-cos_min)*rndm->getUniform();
        EGS_Float sint = 1-cost*cost;
        if (sint > 1e-10) {
            rndm->getAzimuth(cphi,sphi);
            sint = sqrt(sint);
            n.x = sint*cphi;
            n.y = sint*sphi;
        }
        n.z = cost;
        x = n*r_outer;
    }
    else {
        EGS_Float r = r_outer*sqrt(rndm->getUniform());
        rndm->getAzimuth(cphi,sphi);
        x = EGS_Vector(sin_max*cphi,sin_max*sphi,cos_min)*r;
        n = EGS_Vector(cos_min*cphi,cos_min*sphi,-sin_max);
    }
    if (is_down) {
        x.z = -x.z;
        n.z = -n.z;
    }
    u = x - xo;
    EGS_Float di = 1/u.length();
    u *= di;
    wt = u*n*M_PI*r_outer*r_outer*(a_sphere+a_cone)*di*di;
    if (is_limited && wt > 0 && !hitsShell(xo,u)) {
        wt = 0;
    }
    if (T) {
        T->rotate(u);
    }
};

EGS_Float EGS_SphericalShellShape::area() const {
    return 4*M_PI*r_outer*r_outer;
};

extern "C" {

    static void setInputs() {
        inputSet = true;

        setShapeInputs(shapeBlockInput);
        shapeBlockInput->getSingleInput("library")->setValues({"egs_spherical_shell"});

        shapeBlockInput->addSingleInput("midpoint", false, "The midpoint of the shape, (x y z). Defaults to '0 0 0'.");
        shapeBlockInput->addSingleInput("inner radius", true, "The inner radius");
        shapeBlockInput->addSingleInput("outer radius", true, "The outer radius");
        auto hemiPtr = shapeBlockInput->addSingleInput("hemisphere", false, "Truncates the sphere to a hemisphere in positive or negative z, by setting to 1 or -1, respectively.", {"1", "-1"});
        auto halfAngPtr = shapeBlockInput->addSingleInput("half angle", false, "The half angle, in degrees. The shell is truncated by a conical section with the half angle specified. If 'half angle' is negative, the points will sampled with negative z coordinates.");

        hemiPtr->addDependency(halfAngPtr, "", true);
        halfAngPtr->addDependency(hemiPtr, "", true);
    }

    EGS_SPHERICAL_SHELL_EXPORT string getExample() {
        string example;
        example = {
            R"(
    # Example of egs_spherical_shell
    #:start shape:
        library = egs_spherical_shell
        midpoint = 0 0 0
        inner radius = 0.5
        outer radius = 1
        hemisphere = 1
        half angle = 35
    :stop shape:
)"};
        return example;
    }

    EGS_SPHERICAL_SHELL_EXPORT shared_ptr<EGS_BlockInput> getInputs() {
        if(!inputSet) {
            setInputs();
        }
        return shapeBlockInput;
    }

    EGS_SPHERICAL_SHELL_EXPORT EGS_BaseShape *createShape(EGS_Input *input, EGS_ObjectFactory *f) {

        if (!input) {
            egsWarning("createShape(sphericalShell): null input?\n");
            return 0;
        }

        EGS_Float ri, ro;
        int err = input->getInput("inner radius", ri);
        if (err) {
            egsWarning("createShape(sphericalShell): no 'inner radius' input\n");
            return 0;
        }
        else if (ri < 0) {
            egsWarning("createShape(sphericalShell): 'inner radius' must be >= 0\n");
            return 0;
        }

        err = input->getInput("outer radius", ro);
        if (err) {
            egsWarning("createShape(sphericalShell): no 'outer radius' input\n");
            return 0;
        }
        else if (ro < 0) {
            egsWarning("createShape(sphericalShell): 'outer radius' must be >= 0\n");
            return 0;
        }
        else if (ri > ro) {
            egsWarning("createShape(sphericalShell): 'inner radius' must be less than 'outer radius'\n");
            return 0;
        }

        int hemisphere;
        err = input->getInput("hemisphere", hemisphere);
        if (err) {
            hemisphere = 0;
        }
        else if ((hemisphere != 0) && (hemisphere != -1) && (hemisphere != 1)) {
            egsWarning("createShape(sphericalShell): 'hemisphere' must be 1, -1, 0\n");
            return 0;
        }

        EGS_Float half_angle=0, half_angle_deg= 0;
        err = input->getInput("half angle", half_angle_deg);
        if (err) {
            half_angle = 0;
        }
        else {
            half_angle = M_PI/180.*half_angle_deg;
        }

        if (half_angle && hemisphere) {
            egsWarning("createShape(sphericalShell): Hemisphere and half angle specified! Remove one and try again.");
            return 0;
        }


        EGS_SphericalShellShape *result;

        vector<EGS_Float> xo;
        err = input->getInput("midpoint",xo);
        if (err || xo.size() != 3) {
            xo.clear();
            xo.push_back(0);
            xo.push_back(0);
            xo.push_back(0);
        }

        result = new EGS_SphericalShellShape(ri, ro, hemisphere, half_angle, EGS_Vector(xo[0],xo[1],xo[2]));
        result->setName(input);
        result->setTransformation(input);
        return result;
    }

}
