/*
###############################################################################
#
#  EGSnrc egs++ shapes headers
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
#  Author:          Iwan Kawrakow, 2005
#
#  Contributors:    Frederic Tessier
#                   Marc Chamberland
#                   Reid Townson
#
###############################################################################
*/


/*! \file egs_shapes.h
 *  \brief EGS_BaseShape and shape classes header file
 *  \IK
 */

#ifndef EGS_SHAPES_
#define EGS_SHAPES_

#include "egs_vector.h"
#include "egs_transformations.h"
#include "egs_rndm.h"
#include "egs_object_factory.h"
#include "egs_input_struct.h"

#include <string>
using std::string;

class EGS_Input;

inline void setShapeInputs(shared_ptr<EGS_BlockInput> shapePtr) {
    auto libPtr = shapePtr->addSingleInput("library", false, "The type of shape, loaded by shared library in egs++/dso.");
    auto typePtr = shapePtr->addSingleInput("type", false, "The type of shape - this input includes only a small set of simple shapes. For more options, use the 'library' input instead.", {"point", "box", "sphere", "cylinder"});

    // Only one of "library" or "type" are allowed
    libPtr->addDependency(typePtr, "", true);
    typePtr->addDependency(libPtr, "", true);

    // Point
    shapePtr->addSingleInput("position", true, "The x, y, z position that the source will emit particles from.")->addDependency(typePtr, "point");

    // Box
    shapePtr->addSingleInput("box size", true, "The side lengths of the box, in cm. Enter 1 number for a cube, or 3 numbers to denote the x, y, and z side lengths.")->addDependency(typePtr, "box");

    // Sphere
    auto radiusPtr = shapePtr->addSingleInput("radius", true, "The radius of the sphere or cylinder, in cm.");
    radiusPtr->addDependency(typePtr, "sphere");
    auto midPtr = shapePtr->addSingleInput("midpoint", false, "The x, y and z coordinates of the midpoint of the sphere or cylinder, in cm. Defaults to 0, 0, 0.");
    midPtr->addDependency(typePtr, "sphere");

    // Cylinder
    radiusPtr->addDependency(typePtr, "cylinder");
    midPtr->addDependency(typePtr, "cylinder");
    shapePtr->addSingleInput("height", true, "The height of the cylinder, in cm.")->addDependency(typePtr, "cylinder");
    shapePtr->addSingleInput("phi range", false, "The minimum and maximum phi values, in degrees. This allows you restrict the cylinder to a shape like a slice of pie!")->addDependency(typePtr, "cylinder");
    shapePtr->addSingleInput("axis", true, "A unit vector that defines the axis of the cylinder.")->addDependency(typePtr, "cylinder");

    addTransformationBlock(shapePtr);
}

/*! \defgroup Shapes Shapes
  \brief Shapes are objects that can pick random points within
  a certain area or volume.

  Many of the sources used in the standard set of EGSnrc user codes
  and provided as classes derived from EGS_BaseSimpleSource
  determine the direction and position of a particle from the
  following generic algorithm:
    - Set the position \f$\vec{x}\f$ from either a fixed position or a
      random position picked within a certain region in space.
    - Pick a random position \f$\vec{x}'\f$ in some other region in space and
      determine the direction as
      \f$\vec{u}=(\vec{x}' - \vec{x})/|\vec{x}' - \vec{x}|\f$.

  This algorithm does not depend on the details of selecting
  the random positions and is therefore ideally implemented using
  abstract objects that are able to deliver a random position.
  Such objects are called 'shapes' in the egspp framework.
  All concrete shapes available in the EGSnrc C++ class library
  are derived from the abstract EGS_BaseShape class, which
  specifies the interface to shape objects. The most important method
  defined is \link EGS_BaseShape::getPoint() getPoint() \endlink,
  which takes a \link EGS_RandomGenerator random number generator \endlink
  as input and delivers a
  random 3D vector. All shapes can have an
  \link EGS_AffineTransform affine transformation \endlink \f$T\f$,
  which is applied to the random
  position before returning it to the caller.

  A large number of shapes is provided with the egspp package.
  Most shapes are implemented as small DSOs, which are loaded dynamically
  as needed. Such shapes require the \c library key to be
  present in their definition in the input file.
  A few of the most frequently used shapes can still be selected with
  a \c type key for backward compatibility. This usage is deprecated and
  new inputs should use the \c library key instead.

*/

/*! \defgroup SurfaceS Surface Shapes
    \ingroup Shapes
    \brief Surface shapes are shapes that support the \link
    EGS_BaseShape::getPointSourceDirection() getPointSourceDirection()
    \endlink method.

    The base class for surface shapes EGS_SurfaceShape provides a generic
    implementation of the \link
    EGS_BaseShape::getPointSourceDirection() getPointSourceDirection()
    \endlink method
    as long as shapes derived from it define their area.
 */

/*! \brief Base shape class. All shapes in the EGSnrc C++ class
  library are derived from EGS_BaseShape.

  \ingroup Shapes
  \ingroup egspp_main

  This class specifies the interface to shape objects. For more details on
  shapes, see the \ref Shapes "Shapes module documentation"

 */
class EGS_EXPORT EGS_BaseShape : public EGS_Object {

public:

    /*! \brief Construct a shape named \a Name */
    EGS_BaseShape(const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_Object(Name,f), T(0) {
        otype = "base_shape";
    };
    /*! \brief Destructor. Deletes #T if it is not \c null. */
    virtual ~EGS_BaseShape() {
        if (T) {
            delete T;
        }
    };

    /*! \brief Returns a random 3D vector.
     *
     * Uses the virtual function getPoint() to pick a random position and
     * then applies the affine transformation attached to the shape before
     * returning it.
     */
    virtual EGS_Vector getRandomPoint(EGS_RandomGenerator *rndm) {
        if (T) {
            return (*T)*getPoint(rndm);
        }
        else {
            return getPoint(rndm);
        }
    };

    /*! \brief Sample and return a random 3D vector.
     *
     * This virtual function must be reimplemented by derived classes
     * to sample and return random positions from a certain probability
     * distribution using the random number generator \a rndm.
     */
    virtual EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        (void)rndm;
        egsFatal("You need to implement the getPoint function in your "
                 "derived class\n");
        return EGS_Vector();
    };

    /*! \brief Set the transformation attached to this shape.
     *
     * If the input pointed to by \a inp contains a valid transformation
     * definition, this function sets the affine transformation attached to the
     * shape according to this definition.
     *
     * \sa EGS_AffineTransform
     */
    void setTransformation(EGS_Input *inp);

    /*! \brief Set the transformation attached to this shape.
     *
     * The shape makes a copy of the transformation pointed to by \a t.
     */
    void setTransformation(EGS_AffineTransform *t) {
        if (T) {
            delete T;
        }
        T = new EGS_AffineTransform(*t);
    };

    /*! \brief Get a pointer to the affine transformation attached to this
     * shape. */
    const EGS_AffineTransform *getTransform() const {
        return T;
    };

    /*! \brief Create a shape from the information pointed to by \a inp.
     *
     * This static function creates a single shape from the input
     * pointed to by \a inp. It returns a pointer to the newly created
     * shape or \c null, if the information pointed to by \a inp was not
     * sufficient to create a shape.
     */
    static EGS_BaseShape *createShape(EGS_Input *inp);

    /*! \brief Get a pointer to the shape named \a Name.
     *
     * A static list of shapes created so far is maintained internally.
     * If a shape with name \a Name exists in this list, a pointer to
     * this shape is returned. Otherwise the return value is \c null.
     */
    static EGS_BaseShape *getShape(const string &Name);

    /*! Does this shape implement the getPointSourceDirection() method?
     *
     * This virtual function should be re-implemented in derived classes
     * if the shape supports the getPointSourceDirection() method.
     */
    virtual bool supportsDirectionMethod() const {
        return false;
    };

    /* getNextShapePosition is the equivalent of getNextParticle but for a shape object. Its goal is to determine the next state of the geometry, either by synchronizing itself to the
     * source time parameter, or by sampling it's own time parameter and updating itself accordingly if the source has provided no time index.
     *
     *This function has a non-empty implementation in 2 cases.
     *1) it is re implemented in any composite shape, where it will call getNextShapePosition on all of its components
     *2) it is re implemented in the dynamic shape class. This is where the code will find the current (non static) state of the shape. */
    virtual void getNextShapePosition(EGS_RandomGenerator *rndm) {
        (void)rndm;
    };

    /*! Get a random direction given a source position \a xo.
     *
     * This method is used to sample random directions by picking a
     * point \f$\vec{x}\f$ randomly on a certain surface and then
     * setting the direction to \f$(\vec{x}-\vec{x}_0)/|\vec{x}-\vec{x}_0|\f$.
     * This is useful for simulating a point source collimated to a certain
     * solid angle as defined by the surface from which the points
     * \f$\vec{x}\f$ are picked. The method should be re-implemented
     * by shapes being able to pick surface points and to properly set
     * the statistical weight \a wt so that a proper collimated point source
     * probability distribution results.
     */
    virtual void getPointSourceDirection(const EGS_Vector &xo,
                                         EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        (void)xo;
        (void)rndm;
        (void)u;
        (void)wt;
        egsFatal("getPointSourceDirection: you have to implement this "
                 "method for the %s shape if you want to use it\n",otype.c_str());
    };

    /*! Get the area of this shape.
     *
     * This method should be re-implemented by surface shapes to return
     * their area. It is used by some of the particle sources to define
     * fluence as the number of particles per unit area.
     */
    virtual EGS_Float area() const {
        return 1;
    };

    /*! \brief Update the position of the shape if it is in motion
     */
    virtual void updatePosition(EGS_Float time) {
        (void)time;
    };

protected:

    EGS_AffineTransform *T; //!< The affine transformation attached to the shape

};

/*! \brief A surface shape.
 *
 * \ingroup Shapes
 * \ingroup SurfaceS
 * \ingroup egspp_main
 *
 * For convenience, shapes that support the
 * EGS_BaseShape::getPointSourceDirection() method should be derived from
 * this class.
 */
class  EGS_EXPORT EGS_SurfaceShape : public EGS_BaseShape {

public:

    /*! \brief Construct a surface shape named \a Name. */
    EGS_SurfaceShape(const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), A(1) {};
    /*! \brief Destructor. Does nothing. */
    ~EGS_SurfaceShape() {};
    /*! \brief Always returns true. Shapes derived from this class \em must
     * implement the getPoint() method to return points on a given surface.
     */
    bool supportsDirectionMethod() const {
        return true;
    };
    /*! \brief Returns the area of this surface shape */
    EGS_Float area() const {
        return A;
    };
    /*! \brief Get a random direction given a source position \a Xo.
     *
     * \sa EGS_BaseShape::getPointSourceDirection()
     */
    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        EGS_Vector xo = T ? Xo*(*T) : Xo;
        EGS_Vector x = getPoint(rndm);
        u = x - xo;
        EGS_Float d2i = 1/u.length2(), di = sqrt(d2i);
        u *= di;
        wt = A*fabs(u.z)*d2i;
        if (T) {
            T->rotate(u);
        }
    };

protected:

    /*! The surface area of this shape.
     *
     * Derived shapes must set \a A to their area (or reimplement the
     * area() function).
     */
    EGS_Float A;

};

/*! \brief A point shape. This is the simplest shape possible: it simply always
  returns the same point.

  \ingroup Shapes
  \ingroup egspp_main


A Point shape is specified in the input file via
\verbatim
:start shape:
    library = egs_point_shape
    position = px, py, pz
:stop shape:
\endverbatim
 */
class EGS_EXPORT EGS_PointShape : public EGS_BaseShape {

public:

    /*! \brief Construct a point shape located at \a Xo.*/
    EGS_PointShape(const EGS_Vector &Xo = EGS_Vector(),
                   const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), xo(Xo) {
        otype = "point";
    };
    ~EGS_PointShape() { };
    /*! \brief Returns a fixed point */
    EGS_Vector getPoint(EGS_RandomGenerator *) {
        return xo;
    };
    /*! \brief Creates a point shape from the input \a inp and returns
     * a pointer to it.
     */
    EGS_Object *createObject(EGS_Input *inp);

protected:

    EGS_Vector  xo; //!< The point position.

};

/*! \brief A box shape.
 *
 * \ingroup Shapes
 * \ingroup SurfaceS
 *
 *
 * Samples random points within a box of a given size or
 * on the box surface. Specified in the input file via
\verbatim
:start shape:
    library = egs_box_shape
    box size = 1 or 3 inputs defining the box size
:stop shape:
\endverbatim

 */
class EGS_EXPORT EGS_BoxShape : public EGS_BaseShape {

protected:

    EGS_Float  ax, ay, az; //!< The box size

public:

    /*! \brief Create a box shape with unit size. */
    EGS_BoxShape(const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), ax(1), ay(1), az(1) {
        otype="box";
    };
    /*! \brief Create a cube with size \a A. */
    EGS_BoxShape(EGS_Float A, const EGS_AffineTransform *t = 0,
                 const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), ax(A), ay(A), az(A) {
        if (t) {
            T = new EGS_AffineTransform(*t);
        }
        otype="box";
    };
    /*! \brief Create a box shape with size Ax,Ay,Az. */
    EGS_BoxShape(EGS_Float Ax, EGS_Float Ay, EGS_Float Az,
                 const EGS_AffineTransform *t = 0,
                 const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), ax(Ax), ay(Ay), az(Az) {
        if (t) {
            T = new EGS_AffineTransform(*t);
        }
        otype="box";
    };
    /*! \brief Destructor. Does nothing */
    ~EGS_BoxShape() { };

    /*! \brief Returns a point uniformly distributed within the box. */
    EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        EGS_Vector v(ax*(rndm->getUniform()-0.5),
                     ay*(rndm->getUniform()-0.5),
                     az*(rndm->getUniform()-0.5));
        return v;
    };

    /*! \brief Create a box shape from the information pointed to by \a inp and
     * return a pointer to it.
     */
    EGS_Object *createObject(EGS_Input *);

    /*! \brief Returns \c true. (It is easy to implement the
     * getPointSourceDirection() method for a box.)
     */
    bool supportsDirectionMethod() const {
        return true;
    };

    /*! \brief Sets the direction \a u by picking a random point uniformly the
     * on the box surface.
     * \sa EGS_BaseShape::getPointSourceDirection()
     */
    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        EGS_Vector xo = T ? Xo*(*T) : Xo;
        EGS_Float eta = rndm->getUniform()*area();
        if (eta < 2*ax*ay) {
            u.x = ax*(rndm->getUniform()-0.5);
            u.y = ay*(rndm->getUniform()-0.5);
            if (eta < ax*ay) {
                u.z = az/2;
                wt = u.z - xo.z;
            }
            else {
                u.z = -az/2;
                wt = xo.z - u.z;
            }
        }
        else if (eta < 2*(ax*ay + ax*az)) {
            u.x = ax*(rndm->getUniform()-0.5);
            u.z = az*(rndm->getUniform()-0.5);
            if (eta < 2*ax*ay + ax*az) {
                u.y = ay/2;
                wt = u.y - xo.y;
            }
            else {
                u.y = -ay/2;
                wt = xo.y - u.y;
            }
        }
        else {
            eta -= 2*(ax*ay + ax*az);
            u.y = ay*(rndm->getUniform()-0.5);
            u.z = az*(rndm->getUniform()-0.5);
            if (eta < ay*az) {
                u.x = ax/2;
                wt = u.x - xo.x;
            }
            else {
                u.x = -ax/2;
                wt = xo.x - u.x;
            }
        }
        u -= xo;
        EGS_Float d2 = u.length2(), d = sqrt(d2);
        u *= (1/d);
        wt *= (area()/(d2*d));
        if (T) {
            T->rotate(u);
        }
    };
    /*! \brief Returns the box surface area.*/
    EGS_Float area() const {
        return 2*(ax*ay + ax*az + ay*az);
    };

};

/*! \brief A sphere shape.
 *
 * \ingroup Shapes
 * \ingroup SurfaceS
 * \ingroup egspp_main
 *
 *
Samples random points within a sphere or on the spherical surfcace.
Specified in the input file via
\verbatim
:start shape:
    library = egs_sphere_shape
    midpoint = Ox, Oy, Oz
    radius = the sphere radius
:stop shape:
\endverbatim
 */
class EGS_EXPORT EGS_SphereShape : public EGS_BaseShape {

protected:

    EGS_Float  R;     //!< The sphere radius
    EGS_Vector xo;    //!< The sphere midpoint

public:

    /*! \brief Construct a sphere of unit radius about the origin. */
    EGS_SphereShape(const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), R(1), xo() {
        otype="sphere";
    };
    /*! \brief Construct a sphere of radius \a r with midpoint \a Xo */
    EGS_SphereShape(EGS_Float r, const EGS_Vector &Xo = EGS_Vector(0,0,0),
                    const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), R(r), xo(Xo) {
        otype = "sphere";
    };
    /*! Destructor. Does nothing. */
    ~EGS_SphereShape() {};

    /*! \brief Returns a random point within the sphere. */
    EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        EGS_Float r = rndm->getUniform(), r1 = rndm->getUniform(),
                  r2 = rndm->getUniform();
        if (r1 > r) {
            r = r1;
        }
        if (r2 > r) {
            r = r2;
        }
        EGS_Float cost = 2*rndm->getUniform()-1;
        EGS_Float sint = sqrt(1-cost*cost);
        r1 = R*r*sint;
        EGS_Float cphi, sphi;
        rndm->getAzimuth(cphi,sphi);
        return xo + EGS_Vector(r1*cphi,r1*sphi,R*r*cost);
    };

    /*! Create a sphere shape from the information pointed to by \a inp, or null
     * if the information is insufficient.
     */
    EGS_Object *createObject(EGS_Input *inp);

    /*! \brief Returns \c true. (It is easy to implement the
     * getPointSourceDirection() method for a sphere.)
     */
    bool supportsDirectionMethod() const {
        return true;
    };

    /*! \brief Sets the direction \a u by picking a random point uniformly
     * on the sphere surface.
     * \sa EGS_BaseShape::getPointSourceDirection()
     */
    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        EGS_Vector xo = T ? Xo*(*T) : Xo;
        EGS_Float cost = 2*rndm->getUniform()-1;
        EGS_Float sint = 1-cost*cost;
        EGS_Vector x;
        if (sint > epsilon) {
            EGS_Float cphi, sphi;
            rndm->getAzimuth(cphi,sphi);
            sint = R*sqrt(sint);
            x.x = sint*cphi;
            x.y = sint*sphi;
            x.z = R*cost;
        }
        else {
            x.z = R*cost;
        }
        u = (x + this->xo) - xo;
        EGS_Float di = 1/u.length();
        u *= di;
        wt = u*x*4*M_PI*R*di*di;
    };
    /*! \brief Returns the sphere surface area.*/
    EGS_Float area() const {
        return 4*M_PI*R*R;
    };
};

/*! \brief A cylinder shape.

  \ingroup Shapes
  \ingroup SurfaceS
  \ingroup egspp_main


Samples random points within a cylinder or on the cylinder surfcace.
Specified in the input file via
\verbatim
:start shape:
    library = egs_cylinder_shape
    radius = the cylinder radius
    height = the cylinder height
    midpoint = Ox, Oy, Oz (optional)
    axis = ax, ay, az (optional)
:stop shape:
\endverbatim
If the optional \c midpoint and \c axis inputs are missing, the
cylinder is centered about the origin and has its axis along the
z-axis.

 */
class EGS_EXPORT EGS_CylinderShape : public EGS_BaseShape {

protected:

    EGS_Float  R;       //!< Cylinder radius
    EGS_Float  h;       //!< Cylinder height
    EGS_Vector xo;      //!< midpoint
    EGS_Vector a;       //!< Cylinder axis
    EGS_Float  phi_min;
    EGS_Float  phi_max;
    bool       has_phi; //!< True, if azimuthal range restricted

    /*! \brief Get a point uniformly distributed within a circle, or within the
     * azimuthal range if there is one and \a full is not set. */
    inline void getPointInCircle(EGS_RandomGenerator *rndm, EGS_Float &x,
                                 EGS_Float &y, bool full=false) {
        if (!has_phi || full) {
            do {
                x = 2*rndm->getUniform()-1;
                y = 2*rndm->getUniform()-1;
            }
            while (x*x + y*y > 1);
            x *= R;
            y *= R;
        }
        else {
            EGS_Float r = R*sqrt(rndm->getUniform());
            EGS_Float eta = rndm->getUniform();
            EGS_Float phi = phi_min*(1-eta) + phi_max*eta;
            x = r*cos(phi);
            y = r*sin(phi);
        }
    };

    /*! \brief Does the ray from \a x along \a u hit the part of the cylinder
     * that is within the azimuthal range?
     *
     * This is only for a range of more than 180 degrees. The part of the
     * cylinder that is left out is then between two half planes.
     */
    bool hitsLargePhiRange(const EGS_Vector &x, const EGS_Vector &u) const {

        // the part of the ray in the full cylinder is from t0 to t1
        EGS_Float t0 = 0, t1 = veryFar;
        if (u.z != 0) {
            EGS_Float ta = (-h/2-x.z)/u.z, tb = (h/2-x.z)/u.z;
            t0 = max(t0,min(ta,tb));
            t1 = min(t1,max(ta,tb));
        }
        else if (fabs(x.z) > h/2) {
            return false;
        }
        EGS_Float A = u.x*u.x + u.y*u.y, C = x.x*x.x + x.y*x.y - R*R;
        if (A > 0) {
            EGS_Float B = x.x*u.x + x.y*u.y, D = B*B - A*C;
            if (D <= 0) {
                return false;
            }
            D = sqrt(D);
            t0 = max(t0,(-B-D)/A);
            t1 = min(t1,(-B+D)/A);
        }
        else if (C > 0) {
            return false;
        }
        if (t0 >= t1) {
            return false;
        }

        // The part of it that is left out is from s0 to s1. The tolerance is
        // for a source on the axis.
        EGS_Float tol = epsilon*(R+h);
        EGS_Float s0 = t0, s1 = t1;
        EGS_Vector n[2] = {EGS_Vector(-sin(phi_max),cos(phi_max),0),
                           EGS_Vector(sin(phi_min),-cos(phi_min),0)
                          };
        for (int j=0; j<2; j++) {
            EGS_Float nx = n[j]*x, nu = n[j]*u;
            if (nu > 0) {
                s0 = max(s0,-nx/nu);
            }
            else if (nu < 0) {
                s1 = min(s1,-nx/nu);
            }
            else if (nx < -tol) {
                return true;
            }
        }
        return s0 >= s1 || s0 > t0+tol || s1 < t1-tol;
    };


public:

    /*! Construct a cylinder shape with unit radius and height centered about
     * the origin with an axis along the z-axis.
     */
    EGS_CylinderShape(const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(), R(1), h(1), xo(), a(0,0,1),
        phi_min(0), phi_max(2*M_PI), has_phi(false) {
        (void)Name;
        (void)f;
        otype="cylinder";
    };
    EGS_CylinderShape(EGS_Float r, EGS_Float H,
                      const EGS_Vector &Xo = EGS_Vector(0,0,0),
                      const EGS_Vector &A = EGS_Vector(0,0,1),
                      const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), R(r), h(H), xo(Xo), a(A),
        phi_min(0), phi_max(2*M_PI), has_phi(false) {
        EGS_RotationMatrix rmat(a);
        if (xo.length2() > epsilon || !rmat.isI()) {
            T = new EGS_AffineTransform(rmat.inverse(),xo);
        }
        otype="cylinder";
    };
    /*! Construct a cylinder shape with radius \a r and height \a H centered
     * about the origin with axis along the z-axis.
     */
    EGS_CylinderShape(EGS_Float r, EGS_Float H, const EGS_AffineTransform *t,
                      const string &Name="",EGS_ObjectFactory *f=0) :
        EGS_BaseShape(Name,f), R(r), h(H),
        phi_min(0), phi_max(2*M_PI), has_phi(false) {
        if (t) {
            T = new EGS_AffineTransform(*t);
        }
        otype="cylinder";
    };
    /*! Destructor. Does nothing. */
    ~EGS_CylinderShape() { };

    /*! Set a restriction on the azimuthal angular range */
    void setPhiRange(EGS_Float Phi_min, EGS_Float Phi_max) {
        if (Phi_min < Phi_max) {
            phi_min = Phi_min;
            phi_max = Phi_max;
        }
        else                    {
            phi_min = Phi_max;
            phi_max = Phi_min;
        }
        if (phi_max - phi_min < 1.99999*M_PI) {
            has_phi = true;
        }
        else {
            has_phi = false;
        }
    };

    /*! \brief Samples and returns a point uniformly distributed within the
     * cylinder.
     */
    EGS_Vector getPoint(EGS_RandomGenerator *rndm) {
        EGS_Float x,y;
        getPointInCircle(rndm,x,y);
        EGS_Float z = h*(rndm->getUniform()-0.5);
        return EGS_Vector(x,y,z);
    };

    /*! Creates and returns a pointer to a cylinder shape from the information
     * pointed to by \a inp, or \c null if the information is insufficient.
     */
    EGS_Object *createObject(EGS_Input *);

    /*! Get the cylinder radius */
    EGS_Float getRadius() const {
        return R;
    };
    /*! Get the cylinder height */
    EGS_Float getHeight() const {
        return h;
    };

    /*! \brief Returns \c true. (It is easy to implement the
     * getPointSourceDirection() method for a cylinder.)
     */
    bool supportsDirectionMethod() const {
        return true;
    };

    /*! \brief Sets the direction \a u by picking a random point uniformly
     * on the cylinder surface.
     *
     * If the azimuthal range is not larger than 180 degrees, this is the
     * surface of the part of the cylinder within the range, including the flat
     * faces where the range ends if a direction can leave there. For a larger range it is the surface of
     * the full cylinder, and the weight is zero if the direction misses the part
     * within the range.
     * \sa EGS_BaseShape::getPointSourceDirection()
     */
    void getPointSourceDirection(const EGS_Vector &Xo,
                                 EGS_RandomGenerator *rndm, EGS_Vector &u, EGS_Float &wt) {
        EGS_Vector xo = T ? Xo*(*T) : Xo;
        bool is_sector = has_phi && phi_max - phi_min <= M_PI;
        EGS_Float dphi = is_sector ? phi_max - phi_min : 2*M_PI;
        EGS_Float curved = dphi*R*(R+h);            // area without the flat faces
        // Flat faces at the ends of the azimuthal range. They are left out if a
        // direction from xo can not leave the cylinder there.
        EGS_Vector n_min, n_max;
        EGS_Float a_min = 0, a_max = 0;
        if (is_sector) {
            n_min = EGS_Vector(sin(phi_min),-cos(phi_min),0);
            n_max = EGS_Vector(-sin(phi_max),cos(phi_max),0);
            a_min = xo*n_min < -epsilon*R ? R*h : 0;
            a_max = xo*n_max < -epsilon*R ? R*h : 0;
        }
        EGS_Float A = curved + a_min + a_max;
        EGS_Float eta = rndm->getUniform()*A;
        EGS_Vector x;                               // point on cylinder with respect to midpoint
        EGS_Vector n;                               // normal to cylinder at point x
        if (eta < dphi*R*R) {
            getPointInCircle(rndm,x.x,x.y,!is_sector);
            if (2*eta < dphi*R*R) {
                x.z = h/2;    // top face: normal is up
                n.z = 1;
            }
            else {
                x.z = -h/2;    // bottom face: normal is down
                n.z = -1;
            }
        }
        else if (eta < curved) {
            EGS_Float cphi,sphi;
            if (is_sector) {
                EGS_Float phi = phi_min + dphi*rndm->getUniform();
                cphi = cos(phi);
                sphi = sin(phi);
            }
            else {
                rndm->getAzimuth(cphi,sphi);
            }
            x.x = R*cphi;
            x.y = R*sphi;
            x.z = h*(rndm->getUniform()-0.5);
            n.x = x.x;
            n.y = x.y;                   // side face: normal is (x,y)
        }
        else {
            bool is_min = eta < curved + a_min;
            EGS_Float phi = is_min ? phi_min : phi_max;
            EGS_Float r = R*rndm->getUniform();
            x.x = r*cos(phi);
            x.y = r*sin(phi);
            x.z = h*(rndm->getUniform()-0.5);
            n = is_min ? n_min : n_max;
        }
        u = x - xo;                                 // direction vector from origin to cylinder point (T includes the midpoint)
        EGS_Float d2 = u.length2(), d = sqrt(d2);
        u *= (1/d);                                 // normalize direction vectors
        n.normalize();                              // normalize normal
        wt = u*n*A/d2;
        if (has_phi && !is_sector && wt > 0 && !hitsLargePhiRange(xo,u)) {
            wt = 0;
        }
        if (T) {
            T->rotate(u);
        }
    };
    /*! \brief Returns the cylinder surface area. */
    EGS_Float area() const {
        return 2*M_PI*R*(R+h);
    };
};

#endif
