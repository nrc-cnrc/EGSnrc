/*
###############################################################################
#
#  EGSnrc egs++ dynamic shape headers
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
#  Author:          Reid Townson
#
#  Contributors:
#
###############################################################################
*/


/*! \file egs_dynamic_shape.h
 *  \brief A dynamic shape
 *  \RT
 */

#ifndef EGS_DYNAMIC_SHAPE_
#define EGS_DYNAMIC_SHAPE_

#include "egs_shapes.h"
#include "egs_rndm.h"
#include "egs_application.h"

#ifdef WIN32

    #ifdef BUILD_DYNAMIC_SHAPE_DLL
        #define EGS_DYNAMIC_SHAPE_EXPORT __declspec(dllexport)
    #else
        #define EGS_DYNAMIC_SHAPE_EXPORT __declspec(dllimport)
    #endif
    #define EGS_DYNAMIC_SHAPE_LOCAL

#else

    #ifdef HAVE_VISIBILITY
        #define EGS_DYNAMIC_SHAPE_EXPORT __attribute__ ((visibility ("default")))
        #define EGS_DYNAMIC_SHAPE_LOCAL  __attribute__ ((visibility ("hidden")))
    #else
        #define EGS_DYNAMIC_SHAPE_EXPORT
        #define EGS_DYNAMIC_SHAPE_LOCAL
    #endif

#endif

/*! \brief An dynamic shape

\ingroup Shapes

A dynamic shape provides the functionality to model motion of shapes during the simulation. This is automatically synchronized with the motion of sources and geometries. To do this, the dynamic shape applies transformations to any other egs++ shape. By sampling a time index, continuous motion is modelled by interpolating between user-defined control points.

A dynamic shape is defined using
\verbatim
:start shape:
    library = egs_dynamic_shape
    :start shape:
        definition of the shape to be 'dynamic'
    :stop shape:
    :start motion: # units of cm and degrees
        control point = timeIndex(1) xtrans(1) ytrans(1) ztrans(1) xrot(1) yrot(1) zrot(1)
        control point = timeIndex(2) xtrans(2) ytrans(2) ztrans(2) xrot(2) yrot(2) zrot(2)
        .
        .
        .
        control point = timeIndex(N) xtrans(N) ytrans(N) ztrans(N) xrot(N) yrot(N) zrot(N)
    :stop motion:
:stop shape:
\endverbatim

Control points must be defined such that timeIndex(i+1)>=timeIndex(i), where timeIndex(i)
is the value of time index for control point i. The timeIndex(i) are automatically
normalized by timeIndex(N), where N is the number of control points.

A translation from the starting position of the shape is applied according to
xtrans, ytrans and ztrans, after the rotation. The rotation is
\f$R_x({\rm xrot}) R_y({\rm yrot}) R_z({\rm zrot})\f$. If the control points
have 6 values, these are timeIndex, xtrans, ytrans, ztrans, xrot and zrot, and
the rotation is \f$R_z({\rm zrot}) R_x({\rm xrot})\f$, see EGS_RotationMatrix.
Angles are in degrees and translations in cm.

A transformation in the definition of the shape to be dynamic is applied before
the motion, a transformation of the dynamic shape after it.

Continuous, dynamic motion between control points is simulated by choosing a random
number, R, on (0,1] and, for timeIndex(i)<R<=timeIndex(i+1), setting the translation or
rotation parameter P by interpolation:
P=P(i)+[P(i+1)-P(i)]/[timeIndex(i+1)-timeIndex(i)]*[R-timeIndex(i)]

It is generally expected that the user provide timeIndex(1)=0.0. If timeIndex(1)>0.0, the shape is at the position of control point 1 until then. If the source sets a time index above 1, the shape is at the position of control point N.

*/
class EGS_DYNAMIC_SHAPE_EXPORT EGS_DynamicShape : public EGS_BaseShape {

public:

    /*!
     * \brief Constructor for EGS_DynamicShape
     * \param Shape Base shape to be made dynamic
     * \param dyninp Input containing dynamic shape specifications
     * \param Name Name of the dynamic shape
     * \param f EGS_ObjectFactory pointer
     */
    EGS_DynamicShape(EGS_BaseShape *Shape, EGS_Input *dyninp, const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), shape(Shape) {
        if (shape) {
            shape->ref();
            otype = "dynamic ";
            otype += shape->getObjectType();
        }
        else {
            otype = "Invalid DynamicShape";
        }

        // Build dynamic shape is where many of the geometry attributes (including control points) are extracted
        buildDynamicShape(dyninp);

        if (cpts.size() < 2) {
            egsWarning("DynamicShape: not enough or missing control points.\n");
        }
        else {
            int npts = cpts.size();
            for (int i=0; i<npts; i++) {
                if (i>0 && cpts[i].time < cpts[i-1].time-epsilon) {
                    egsWarning("DynamicShape: time index of control point %i < time index of control point %i\n",i,i-1);
                }
                if (cpts[i].time<0.0) {
                    egsWarning("DynamicShape: time index of control point %i < 0.0\n",i);
                }
            }

            // Normalize time values
            for (int i=0; i<npts-1; i++) {
                cpts[i].time /= cpts[npts-1].time;
            }
        }
    };

    /*!
     * \brief Destructor for EGS_DynamicShape
     */
    ~EGS_DynamicShape() {
        EGS_Object::deleteObject(shape);
    };

    /*!
     * \brief Get a random point from the dynamic shape
     *
     * The point is from the base shape, with its own transformation, moved to
     * the position of the shape at the current time index.
     *
     * \param rndm Random number generator
     * \return Random point as an EGS_Vector
     */
    EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        getNextShapePosition(rndm);
        return motion*shape->getRandomPoint(rndm);
    };

    /*!
     * \brief Get the area of the base shape
     */
    EGS_Float area() const {
        return shape->area();
    };

    /*!
     * \brief Structure representing a control point for dynamic motion
     */
    struct EGS_ControlPoint {
        EGS_Float time;     //!< Time index for control point
        vector<EGS_Float> trnsl; //!< Vector specifying x, y, z translation
        vector<EGS_Float> rot;   //!< Rotation vector
    };

    /*!
     * \brief Get the direction of the point source for a given position
     * \param Xo Position vector
     * \param rndm Random number generator
     * \param u Direction vector
     * \param wt Weight
     */
    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        if (shape->supportsDirectionMethod()) {
            getNextShapePosition(rndm);
            EGS_Vector xo = T ? Xo*(*T) : Xo;
            shape->getPointSourceDirection(xo*motion, rndm, u, wt);
            motion.rotate(u);
            if (T) {
                T->rotate(u);
            }
        }
    }

protected:

    EGS_BaseShape  *shape;    //!< Base shape made dynamic

    EGS_AffineTransform motion; //!< Motion of the base shape at the current time index

    vector<EGS_ControlPoint> cpts; //!< Control points

    int ncpts; //!< Number of control points

    EGS_Float ptime; //!< Time index corresponding to particle

    /*!
     * \brief Get the next state of the dynamic shape
     * \param rndm Random number generator
     */
    void getNextShapePosition(EGS_RandomGenerator *rndm);

    /*!
     * \brief Determine whether the simulation geometry contains a dynamic shape
     * \param hasdynamic Boolean indicating if the simulation geometry contains a dynamic shape
     */
    void containsDynamic(bool &hasdynamic) {
        hasdynamic = true;
    }

    /*!
     * \brief Check if the shape supports the direction method
     * \return Boolean indicating if the shape supports the direction method
     */
    bool supportsDirectionMethod() const {
        return shape->supportsDirectionMethod();
    }

    /*!
     * \brief Extract coordinates for the next dynamic shape position
     *
     * A time index before the first control point gives the position of the first control point, a time index after the last one that of the last one.
     *
     * \param rand Random number for time sampling
     * \param gipt EGS_ControlPoint structure to store the coordinates
     * \return 0
     */
    int getCoord(EGS_Float rand, EGS_ControlPoint &gipt);

    /*!
     * \brief Build the dynamic shape using input specifications
     * \param dyninp Input containing dynamic shape specifications
     */
    void buildDynamicShape(EGS_Input *dyninp);

};

#endif
