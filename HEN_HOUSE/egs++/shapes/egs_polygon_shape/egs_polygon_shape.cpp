/*
###############################################################################
#
#  EGSnrc egs++ polygon shape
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
#  Contributors:    Randle Taylor
#                   Reid Townson
#                   Hannah Gallop
#
###############################################################################
*/


/*! \file egs_polygon_shape.cpp
 *  \brief A polygon shape
 *  \IK
 */

#include "egs_polygon_shape.h"
#include "egs_polygon.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_math.h"

static bool EGS_POLYGON_SHAPE_LOCAL inputSet = false;
static shared_ptr<EGS_BlockInput> EGS_POLYGON_SHAPE_LOCAL shapeBlockInput = make_shared<EGS_BlockInput>("shape");

EGS_TriangleShape::EGS_TriangleShape(const vector<EGS_Float> &points,
                                     const string &Name, EGS_ObjectFactory *f) : EGS_SurfaceShape(Name,f) {
    xo = points[0];
    yo = points[1];
    ax = points[2] - xo;
    ay = points[3] - yo;
    bx = points[4] - xo;
    by = points[5] - yo;
    A = 0.5*fabs(ax*by-ay*bx);
}

EGS_TriangleShape::EGS_TriangleShape(const EGS_Float *points,
                                     const string &Name, EGS_ObjectFactory *f) : EGS_SurfaceShape(Name,f) {
    xo = points[0];
    yo = points[1];
    ax = points[2] - xo;
    ay = points[3] - yo;
    bx = points[4] - xo;
    by = points[5] - yo;
    A = 0.5*fabs(ax*by-ay*bx);
}

// Twice the area of the triangle a, b, c. Positive if the points are in
// counter-clockwise order, zero if they are on a line within the rounding error
// of the coordinates, which are not larger than size.
static EGS_Float getArea2(const EGS_2DVector &a, const EGS_2DVector &b,
                          const EGS_2DVector &c, EGS_Float size) {
    EGS_2DVector u(b-a), v(c-a);
    EGS_Float area2 = u%v;
    return fabs(area2) > epsilon*size*(u.length()+v.length()) ? area2 : 0;
}

EGS_PolygonShape::EGS_PolygonShape(const vector<EGS_Float> &points,
                                   const string &Name, EGS_ObjectFactory *f) : EGS_SurfaceShape(Name,f) {
    // The corners, without the last one if it repeats the first one
    int np = points.size()/2;
    EGS_Float auxx = points[2*np-2] - points[0];
    EGS_Float auxy = points[2*np-1] - points[1];
    if (np > 3 && auxx*auxx + auxy*auxy <= epsilon) {
        np--;
    }
    vector<EGS_2DVector> p;
    EGS_Float sum = 0, size = 0;
    for (int j=0; j<np; j++) {
        int j1 = (j+1)%np;
        p.push_back(EGS_2DVector(points[2*j],points[2*j+1]));
        // relative to the first point, for less rounding
        sum += (points[2*j]-points[0])*(points[2*j1+1]-points[1]) -
               (points[2*j1]-points[0])*(points[2*j+1]-points[1]);
        size = max(size,max(fabs(points[2*j]),fabs(points[2*j+1])));
    }

    // Is there a side that crosses another one?
    for (int i=0; i<np; i++) {
        const EGS_2DVector &a = p[i], &b = p[(i+1)%np];
        for (int j=i+2; j<np; j++) {
            const EGS_2DVector &c = p[j], &d = p[(j+1)%np];
            if (getArea2(a,b,c,size)*getArea2(a,b,d,size) < 0 &&
                    getArea2(c,d,a,size)*getArea2(c,d,b,size) < 0) {
                egsFatal("EGS_PolygonShape: the side from (%g,%g) to (%g,%g) "
                         "crosses the side from (%g,%g) to (%g,%g).\n",
                         a.x,a.y,b.x,b.y,c.x,c.y,d.x,d.y);
            }
        }
    }

    // Split the polygon into triangles by cutting off one corner at a time. A
    // corner can be cut off if it points outwards and no other corner is inside
    // or on the triangle that it forms with its two neighbours. A corner on the
    // line between its neighbours can always be cut off. A polygon always has a
    // corner to cut off if its sides do not cross or touch.
    EGS_Float sgn = sum < 0 ? -1 : 1;
    n = 0;
    triangle = new EGS_TriangleShape* [np-2];
    EGS_Float p_tmp[6];
    while (p.size() > 3) {
        int nc = p.size(), icut = -1;
        for (int i=0; i<nc && icut<0; i++) {
            const EGS_2DVector &a = p[(i+nc-1)%nc], &b = p[i], &c = p[(i+1)%nc];
            EGS_Float area2 = sgn*getArea2(a,b,c,size);
            if (area2 < 0 || (area2 == 0 && (a-b)*(c-b) > 0)) {
                continue;
            }
            icut = i;
            for (int j=2; j<nc-1 && area2>0; j++) {
                const EGS_2DVector &q = p[(i+j)%nc];
                if ((q-a).length2() > 0 && (q-c).length2() > 0 &&
                        sgn*getArea2(a,b,q,size) >= 0 &&
                        sgn*getArea2(b,c,q,size) >= 0 &&
                        sgn*getArea2(c,a,q,size) >= 0) {
                    icut = -1;
                    break;
                }
            }
        }
        if (icut < 0) {
            egsFatal("EGS_PolygonShape: the polygon can not be split into "
                     "triangles. Some of its sides cross or touch.\n");
        }
        for (int k=0; k<3; k++) {
            const EGS_2DVector &q = p[(icut+nc-1+k)%nc];
            p_tmp[2*k] = q.x;
            p_tmp[2*k+1] = q.y;
        }
        triangle[n++] = new EGS_TriangleShape(p_tmp);
        p.erase(p.begin()+icut);
    }
    if (sgn*getArea2(p[0],p[1],p[2],size) < 0) {
        egsFatal("EGS_PolygonShape: the polygon can not be split into "
                 "triangles. Some of its sides cross or touch.\n");
    }
    for (int k=0; k<3; k++) {
        p_tmp[2*k] = p[k].x;
        p_tmp[2*k+1] = p[k].y;
    }
    triangle[n++] = new EGS_TriangleShape(p_tmp);

    // Pick the triangles according to their areas
    EGS_Float *xc = new EGS_Float [n], *yc = new EGS_Float [n];
    A = 0;
    for (int i=0; i<n; i++) {
        xc[i] = i;
        yc[i] = triangle[i]->area();
        A += yc[i];
    }
    table = new EGS_AliasTable(n,xc,yc,0);
    delete [] xc;
    delete [] yc;
}

extern "C" {

    static void setInputs() {
        inputSet = true;

        setShapeInputs(shapeBlockInput);
        shapeBlockInput->getSingleInput("library")->setValues({"egs_polygon_shape"});

        shapeBlockInput->addSingleInput("points", true, "A list of at least 3 2D points (at least 6 floating numbers). By default these are in the x-y plane at z=0; use a transformation to adjust.");
    }

    EGS_POLYGON_SHAPE_EXPORT string getExample() {
        string example;
        example = {
            R"(
    # Example of egs_polygon_shape
    #:start shape:
        library = egs_polygon_shape
        points = list of 2D points
    :stop shape:
)"};
        return example;
    }

    EGS_POLYGON_SHAPE_EXPORT shared_ptr<EGS_BlockInput> getInputs() {
        if(!inputSet) {
            setInputs();
        }
        return shapeBlockInput;
    }

    EGS_POLYGON_SHAPE_EXPORT EGS_BaseShape *createShape(EGS_Input *input,
            EGS_ObjectFactory *f) {
        if (!input) {
            egsWarning("createShape(polygon): null input?\n");
            return 0;
        }
        vector<EGS_Float> points;
        int err = input->getInput("points",points);
        if (err) {
            egsWarning("createShape(polygon): no 'points' input\n");
            return 0;
        }
        int np = points.size();
        if ((np%2) != 0) {
            egsWarning("createShape(polygon): you must input an even number of"
                       " floating numbers\n");
            return 0;
        }
        if (np < 6) {
            egsWarning("createShape(polygon): you must input at least 3 2D points"
                       " to form a polygon\n");
            return 0;
        }
        EGS_BaseShape *shape;
        if (np == 6) {
            shape = new EGS_TriangleShape(points,"",f);
        }
        else {
            shape = new EGS_PolygonShape(points,"",f);
        }
        shape->setName(input);
        shape->setTransformation(input);
        return shape;
    }

}
