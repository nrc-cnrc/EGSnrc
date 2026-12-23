/*
###############################################################################
#
#  EGSnrc egs++ isotropic source headers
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
#  Contributors:    Long Zhang
#                   Frederic Tessier
#                   Reid Townson
#                   Ernesto Mainegra-Hing
#                   Hugo Bouchard
#                   Hubert Ho
#                   Marc Chamberland
#                   Reid Townson
#
###############################################################################
*/


/*! \file egs_isotropic_source.h
 *  \brief An isotropic source
 *  \IK
 */

#ifndef EGS_ISOTROPIC_SOURCE_
#define EGS_ISOTROPIC_SOURCE_

#include "egs_vector.h"
#include "egs_base_source.h"
#include "egs_rndm.h"
#include "egs_shapes.h"
#include "egs_base_geometry.h"
#include "egs_math.h"


#ifdef WIN32

    #ifdef BUILD_ISOTROPIC_SOURCE_DLL
        #define EGS_ISOTROPIC_SOURCE_EXPORT __declspec(dllexport)
    #else
        #define EGS_ISOTROPIC_SOURCE_EXPORT __declspec(dllimport)
    #endif
    #define EGS_ISOTROPIC_SOURCE_LOCAL

#else

    #ifdef HAVE_VISIBILITY
        #define EGS_ISOTROPIC_SOURCE_EXPORT __attribute__ ((visibility ("default")))
        #define EGS_ISOTROPIC_SOURCE_LOCAL  __attribute__ ((visibility ("hidden")))
    #else
        #define EGS_ISOTROPIC_SOURCE_EXPORT
        #define EGS_ISOTROPIC_SOURCE_LOCAL
    #endif

#endif

/*! \brief An isotropic source

  \ingroup Sources

An isotropic source is a source that delivers particles of a given
\c charge with directions uniformly distributed in \f$4 \pi\f$ emitted from
\link EGS_BaseShape any shape \endlink with \link EGS_BaseSpectrum any spectrum.
\endlink
It is defined most simply using the following input:
\verbatim
:start source:
    library = egs_isotropic_source
    name = some_name
    :start shape:
        definition of the shape
    :stop shape:
    :start spectrum:
        definition of the spectrum
    :stop spectrum:
    charge = -1 or 0 or 1 for electrons or photons or positrons
    min theta = 80  [degree] (optional)
    max theta = 100 [degree] (optional)
    min phi   = 80  [degree] (optional)
    max phi   = 100 [degree] (optional)
    geometry = some_name          # Optional, only particles inside the geometry
                                  # or inside some of its regions are generated.
    region selection = IncludeAll # Optional, only for a valid geometry defined as above.
                                  # Also possible: ExcludeAll, IncludeSelected, ExcludeSelected.
                                  # Defaults to IncludeAll.
    selected regions = ir1,...    # If IncludeSelected or ExcludeSelected above, then user must
                                  # enter the desired regions to be excluded or included. If
                                  # no region provided, region selection switches to:
                                  #        IncludeAll if IncludeSelected
                                  #        ExcludeAll if ExcludeSelected

    medium selection = IncludeSelected # Optional, only for a valid geometry defined as above. Valid options are IncludeSelected or ExcludeSelected
    selected media = med1 med2    # If IncludeSelected or ExcludeSelected is set for medium selection
                                  # enter a list of medium names

:stop source:
\endverbatim

Collimation of the source may be performed by providing a range over phi (0–360
degrees) or theta (0–180 degrees). In both cases, max must be strictly greater
than min. For phi, note that the range may straddle the 0/360 degree boundary.
For example, to collimate from 350 to 10 degrees, set min_phi = 350 and max_phi
= 370 (i.e. add 360 to the desired upper value). For theta, no such wrap-around
is possible: max_theta must simply be greater than min_theta within the 0–180
degree range.

It is also possible to generate source particles from a more complex shape
by including or excluding geometry regions. This is done by providing
the \c geometry name to operate on, a <tt>region selection</tt> mode, and
<tt>selected regions</tt> for the region selection operation. The <tt>selected
regions</tt> tag is necessary and used only for \c IncludeSelected and
\c ExcludeSelected modes.

The available region selection modes are described below. A particle is
generated within the defined shape uniformly, and kept only if it meets the
corresponding condition:

\li <tt>IncludeAll</tt> - particle is inside \c geometry
\li <tt>ExcludeAll</tt> - particle is NOT inside \c geometry
\li <tt>IncludeSelected</tt> - particle is inside \c geometry AND in one of
<tt>selected regions</tt>
\li <tt>ExcludeSelected</tt> - particle is not inside \c geometry OR not in
one of <tt>selected regions</tt>

AND meets the corresponding condition, for filtering by <tt>medium selection</tt>:

\li <tt>IncludeSelected</tt> - particle is inside \c geometry AND in one of
<tt>selected media</tt>
\li <tt>ExcludeSelected</tt> - particle is not inside \c geometry OR not in
one of <tt>selected media</tt>

\verbatim
:start source:
    library = egs_isotropic_source
    name = some_name
    geometry = a geometry to modify particle generation (optional)
    region selection = IncludeAll or ExcludeAll or IncludeSelected or ExcludeSelected (optional)
    selected regions = regions to use (only for IncludeSelected or ExcludeSelected)
    medium selection = IncludeSelected or ExcludeSelected (optional)
    selected media = media to use (only for IncludeSelected or ExcludeSelected)
    :start shape:
        definition of the shape to generate particles within
    :stop shape:
    :start spectrum:
        definition of the spectrum
    :stop spectrum:
    charge = -1 or 0 or 1 for electrons or photons or positrons
    min theta = 80  [degree] (optional)
    max theta = 100 [degree] (optional)
    min phi = 80  [degree] (optional)
    max phi = 100 [degree] (optional)
:stop source:
\endverbatim

It is worth noting that the functionality of source 3 in the RZ series
of user codes or source 6 in DOSXYZnrc can be reproduced with
the isotropic source from the EGSnrc C++ class library.

Here is an example of two spheres in a box emitting isotropic photons. Only
the geometry and source blocks are provided:
\verbatim
:start geometry definition:
    :start geometry:
        name        = my_box
        library     = egs_box
        box size    = 1 2 3
        :start media input:
            media = H2O521ICRU
        :stop media input:
    :stop geometry:
    :start geometry:
        name        = sphere1
        library     = egs_spheres
        midpoint = 0 0 1
        radii = 0.3
        :start media input:
            media = AIR521ICRU
        :stop media input:
    :stop geometry:
    :start geometry:
        name        = sphere2
        library     = egs_spheres
        midpoint = 0 0 -1
        radii = 0.3
        :start media input:
            media = AIR521ICRU
        :stop media input:
    :stop geometry:
    :start geometry:
        name        = my_envelope
        library     = egs_genvelope
        base geometry = my_box
        inscribed geometries = sphere1 sphere2
    :stop geometry:

    simulation geometry = my_envelope

:stop geometry definition:
:start source definition:
    :start source:
        name                = my_source
        library             = egs_isotropic_source
        charge              = 0
        geometry            = my_envelope
        region selection    = IncludeSelected
        selected regions    = 1 2
        :start shape:
            library  = egs_box_shape
            box size    = 1 2 3
            :start media input:
                media = H2O521ICRU
            :stop media input:
        :stop shape:
        :start spectrum:
            type = monoenergetic
            energy = 1
        :stop spectrum:
    :stop source:

    simulation source = my_source

:stop source definition:
\endverbatim
\image html egs_isotropic_source.png "An example of two spheres emitting isotropic photons"
*/

class EGS_ISOTROPIC_SOURCE_EXPORT EGS_IsotropicSource :
    public EGS_BaseSimpleSource {

public:

    /*! \brief Geometry confinement options */
    enum GeometryConfinement {
        IncludeAll      = 0,
        ExcludeAll      = 1,
        IncludeSelected = 2,
        ExcludeSelected = 3
    };

    /*! \brief Constructor

    Construct an isotropic source with charge \a Q, spectrum \a Spec
    and emitting particles from the shape \a Shape
    */
    EGS_IsotropicSource(int Q, EGS_BaseSpectrum *Spec, EGS_BaseShape *Shape,
                        EGS_BaseGeometry *geometry,
                        const string &Name="", EGS_ObjectFactory *f=0) :
        EGS_BaseSimpleSource(Q,Spec,Name,f), shape(Shape),
        geom(geometry), regions(0), min_theta(85.), max_theta(95.),
        buf_1(1), buf_2(-1), min_phi(0), max_phi(2*M_PI),
        nrs(0), gc(IncludeAll), media(0), nms(0), gcm(IncludeSelected) {
        setUp();
    };

    /*! \brief Constructor

    Construct an isotropic source from the information pointed to by \a inp.
    */
    EGS_IsotropicSource(EGS_Input *, EGS_ObjectFactory *f=0);
    ~EGS_IsotropicSource() {
        EGS_Object::deleteObject(shape);
        if (geom) {
            if (!geom->deref()) {
                delete geom;
            }
        }
        if (nrs > 0 && regions) {
            delete [] regions;
        }
        if (nms > 0 && media) {
            delete [] media;
        }
    };

    void getPositionDirection(EGS_RandomGenerator *rndm,
                              EGS_Vector &x, EGS_Vector &u, EGS_Float &wt) {
        bool ok = true;
        bool ok2 = true;
        int ntry = 0;
        do {
            x = shape->getRandomPoint(rndm);
            if (geom) {
                // Filter by region
                if (gc == IncludeAll) {
                    ok = geom->isInside(x);
                }
                else if (gc == ExcludeAll) {
                    ok = !geom->isInside(x);
                }
                else if (gc == IncludeSelected) {
                    ok = false;
                    int ireg = geom->isWhere(x);
                    for (int j=0; j<nrs; ++j) {
                        if (ireg == regions[j]) {
                            ok = true;
                            break;
                        }
                    }
                }
                else if (gc == ExcludeSelected) {
                    ok = true;
                    int ireg = geom->isWhere(x);
                    for (int j=0; j<nrs; ++j) {
                        if (ireg == regions[j]) {
                            ok = false;
                            break;
                        }
                    }
                }

                // Filter by medium
                if (ok && nms > 0) {
                    if (gcm == IncludeSelected) {
                        ok2 = false;
                        int ireg = geom->isWhere(x);
                        int currentMedium = geom->medium(ireg);
                        for (int j=0; j<nms; ++j) {
                            if (currentMedium == media[j]) {
                                ok2 = true;
                                break;
                            }
                        }
                    }
                    else if (gcm == ExcludeSelected) {
                        ok2 = true;
                        int ireg = geom->isWhere(x);
                        int currentMedium = geom->medium(ireg);
                        for (int j=0; j<nms; ++j) {
                            if (currentMedium == media[j]) {
                                ok2 = false;
                                break;
                            }
                        }
                    }
                }

                // Combine the filtering by region and medium
                if (ok2 == false) {
                    ok = false;
                }
            }
            ntry++;
            if (ntry > 100000) {
                egsFatal("\nEGS_IsotropicSource::getPositionDirection:\n"
                         " For target shape %s, which is of type %s:\n"
                         " Failed to create a particle from the source after 100 000 attempts\n"
                         " Please ensure your .egsinp source definition -> source"
                         " -> shape encompasses the source region.\n",
                         shape->getObjectName().c_str(),
                         shape->getObjectType().c_str());
            }
        }
        while (!ok);
        u.z = buf_1 - rndm->getUniform()*(buf_1 - buf_2);
        EGS_Float sinz = 1-u.z*u.z;
        if (sinz > epsilon) {
            sinz = sqrt(sinz);
            EGS_Float cphi, sphi;
            EGS_Float phi = min_phi +(max_phi - min_phi)*rndm->getUniform();
            cphi = cos(phi);
            sphi = sin(phi);
            u.x = sinz*cphi;
            u.y = sinz*sphi;
        }
        else {
            u.x = 0;
            u.y = 0;
        }
        wt = 1;
    };

    EGS_Float getFluence() const {
        return count;
    };

    bool storeFluenceState(ostream &) const {
        return true;
    };

    bool setFluenceState(istream &) {
        return true;
    };

    bool isValid() const {
        return (s != 0 && shape != 0);
    };

protected:

    EGS_BaseShape    *shape;  //!< The shape from which particles are emitted.
    EGS_BaseGeometry *geom;
    int              *regions, *media;

    void setUp();

    EGS_Float min_theta, max_theta;
    EGS_Float buf_1, buf_2; //! avoid multi-calculating cos(min_theta) and cos(max_theta)
    EGS_Float min_phi, max_phi;

    int                 nrs, nms;
    GeometryConfinement gc, gcm;
};

#endif
