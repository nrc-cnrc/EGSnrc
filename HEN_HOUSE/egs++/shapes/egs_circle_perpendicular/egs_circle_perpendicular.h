/*
###############################################################################
#
#  EGSnrc egs++ circle perpendicular shape headers
#  Copyright (C) 2015 National Research Council Canada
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
#  Author:          Reid Townson, 2020
#
#  Contributors:    Patrick Saull
#
###############################################################################
*/


/*! \file egs_circle_perpendicular.h
 *  \brief A circular shape perpendicular to source particles
 *  \RT
 */

#ifndef EGS_CIRCLE_PERPENDICULAR_
#define EGS_CIRCLE_PERPENDICULAR_

#include "egs_shapes.h"
#include "egs_rndm.h"
#include "egs_math.h"

#ifdef WIN32

    #ifdef BUILD_CIRCLE_PERPENDICULAR_DLL
        #define EGS_CIRCLE_PERPENDICULAR_EXPORT __declspec(dllexport)
    #else
        #define EGS_CIRCLE_PERPENDICULAR_EXPORT __declspec(dllimport)
    #endif
    #define EGS_CIRCLE_PERPENDICULAR_LOCAL

#else

    #ifdef HAVE_VISIBILITY
        #define EGS_CIRCLE_PERPENDICULAR_EXPORT __attribute__ ((visibility ("default")))
        #define EGS_CIRCLE_PERPENDICULAR_LOCAL  __attribute__ ((visibility ("hidden")))
    #else
        #define EGS_CIRCLE_PERPENDICULAR_EXPORT
        #define EGS_CIRCLE_PERPENDICULAR_LOCAL
    #endif

#endif

/*! \brief A circle shape perpendicular to source particles.

\ingroup Shapes
\ingroup SurfaceS

This shape is specified via
\verbatim
:start shape:
    library = egs_circle_perpendicular
    radius = the circle radius
    midpoint = Ox, Oy (optional)
    inner radius = the inner radius (optional)
:stop shape:
\endverbatim
and delivers points uniformly distributed within a circle.
The surface of this circle is always perpendicular to a ray based on the
source particle position,
when this shape is used as the target in a source that calls the
getPointSourceDirection() function. For example, in a
\link EGS_CollimatedSource collimated source \endlink
when a source shape and target shape are defined, the special properties
of this circle only apply when it is used as the target shape. Otherwise,
it behaves like an \link EGS_CircleShape egs_circle \endlink.

For each source particle, when getPointSourceDirection() is called, the
circle shape is rotated so that the circle surface is perpendicular to the
vector between the source particle location and the origin of the circle. In
effect this means that the source particles see a sphere instead of a
circle, except that for a given particle, the possible target locations
are on the surface of a circle rather than within a sphere.

If you place a transformation block inside this shape, to perform
an \link EGS_AffineTransform affine transformation \endlink, it moves
the midpoint of the circle. The rotation has no other effect, since the
surface is then rotated to be perpendicular to the source particle.

If an inner radius is specified,
the points will be within the ring between the <code>inner radius</code>
and the \c radius. Points within a circle in planes other
than the xy-plane at z=0 can be obtained by attaching an
\link EGS_AffineTransform affine transformation \endlink
to the circle shape.
*/
class EGS_CIRCLE_PERPENDICULAR_EXPORT EGS_CirclePerpendicularShape : public EGS_SurfaceShape {

public:

    /*! \brief Conctruct a circle with midpoint given by \a Xo and \a Yo,
    radius \a R and innder radius \a R_i */
    EGS_CirclePerpendicularShape(EGS_Float Xo, EGS_Float Yo, EGS_Float R, EGS_Float R_i = 0,
                                 const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_SurfaceShape(Name,f), xo(Xo), yo(Yo), ro(R_i), dr(R-R_i) {
        otype = "circle";
        if (dr < 0) {
            ro = R;
            dr = R_i - R;
        }
        A = M_PI*dr*(dr + 2*ro);
    };
    ~EGS_CirclePerpendicularShape() {};
    EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        EGS_Float r = ro + dr*sqrt(rndm->getUniform());
        EGS_Float cphi, sphi;
        rndm->getAzimuth(cphi,sphi);
        return EGS_Vector(xo + r*cphi, yo + r*sphi, 0);
    };

    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {

        // The source position in the frame of the shape
        EGS_Vector xs = T ? Xo*(*T) : Xo;

        // Vector from the source to the midpoint of the circle
        EGS_Vector xm(xo, yo, 0);
        EGS_Vector um = xm - xs;
        EGS_Float dist = um.length();

        // Pick a point on the circle relative to its midpoint, then rotate the
        // circle about its midpoint so that it is perpendicular to um. The
        // matrix takes the line along um to the z-axis, so multiplying with it
        // from the right takes the normal of the circle to that line.
        EGS_Vector x = getPoint(rndm) - xm;
        EGS_RotationMatrix rotation(EGS_RotationMatrix::fromAxis(um));
        x = x*rotation;

        // The weight is A*cos(theta)/d^2, with d the distance to the point and
        // theta the angle between u and the normal, so cos(theta) = dist/d
        u = um + x;
        EGS_Float di = 1/u.length();
        u *= di;
        wt = A*dist*di*di*di;

        if (T) {
            T->rotate(u);
        }
    };

protected:

    EGS_Float xo, yo, ro, dr;
};

#endif
