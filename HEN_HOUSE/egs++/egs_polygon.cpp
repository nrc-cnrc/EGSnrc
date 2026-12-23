/*
###############################################################################
#
#  EGSnrc egs++ polygon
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
#  Contributors:    Reid Townson
#
###############################################################################
*/


/*! \file egs_polygon.cpp
 *  \brief EGS_2DPolygon implementation
 *  \IK
 */

#include "egs_polygon.h"

bool EGS_2DPolygon::checkCCW(const vector<EGS_2DVector> &points) {
    double A = 0;
    for (int j=0; j<points.size()-1; j++) {
        // relative to the first point, for less rounding
        A += (points[j]-points[0])%(points[j+1]-points[0]);
    }
    if (A > 0) {
        return true;
    }
    else {
        return false;
    }
}

EGS_2DPolygon::~EGS_2DPolygon() {
    delete [] a;
    delete [] p;
    delete [] d;
    delete [] pc;
    delete [] uj;
    if (!is_convex) {
        delete cpol;
        for (int j=0; j<ncut; j++) {
            delete cut[j];
        }
        delete [] cut;
    }
}

EGS_2DPolygon::EGS_2DPolygon(vector<EGS_2DVector> &points, bool Open) {
    int n = points.size();
    open = Open;
    EGS_2DVector test(points[0]-points[n-1]);
    if (test.length2() > epsilon) {
        points.push_back(points[0]);
        n++;
    }
    bool ccw = checkCCW(points);
    // Remove points that are too close to each other.
    EGS_2DVector *pp = new EGS_2DVector [n];
    pp[0] = points[0];
    int jj=1;
    int j;
    for (j=1; j<n; j++) {
        EGS_2DVector aux(points[j]-pp[jj-1]);
        if (aux.length2() > epsilon) {
            pp[jj++] = points[j];
        }
    }
    n = jj;
    // now check for points on a line
    for (j=0; j<n-2; j++) {
        EGS_2DVector aa(pp[j+1]-pp[j]), bb(pp[j+2]-pp[j]);
        if (fabs(aa%bb) < epsilon) {
            // If the side goes there and back, both of its ends are removed.
            int nrem = n > 5 && bb.length2() <= epsilon ? 2 : 1;
            for (int i=j+1; i<n-nrem; i++) {
                pp[i] = pp[i+nrem];
            }
            n -= nrem;
            if (nrem == 2) {
                j = max(j-2,-1);   // now the previous point can be on a line
            }
        }
    }
    np = n;
    p = new EGS_2DVector [np];
    for (j=0; j<n; j++) {
        p[j] = pp[j];
    }
    delete [] pp;
    // now make line normals pointing inwards.
    a = new EGS_2DVector [np-1];
    d = new EGS_Float [np-1];
    uj = new EGS_2DVector [np-1];
    pc = new bool [np-1];
    xmin = veryFar, xmax = -veryFar;
    ymin = veryFar, ymax = -veryFar;
    for (j=0; j<np-1; j++) {
        pc[j] = true;
        if (p[j].x < xmin) {
            xmin = p[j].x;
        }
        if (p[j].x > xmax) {
            xmax = p[j].x;
        }
        if (p[j].y < ymin) {
            ymin = p[j].y;
        }
        if (p[j].y > ymax) {
            ymax = p[j].y;
        }
        uj[j] = p[j+1]-p[j];
        if (ccw) {
            a[j] = EGS_2DVector(-uj[j].y,uj[j].x);
        }
        else {
            a[j] = EGS_2DVector(uj[j].y,-uj[j].x);
        }
        a[j].normalize();
        d[j] = a[j]*p[j];
    }
    // now see if the polygon is convex
    is_convex = true;
    if (np == 4) {
        return;    // triangles are always convex.
    }
    open = false; // we can not have open polygons
    for (j=0; j<np-1; j++) {
        int j1 = j+1;
        if (j1 == np-1) {
            j1=0;
        }
        bool is_ok = true;
        for (int i=0; i<np-1; i++) {
            if (i != j && i != j1) {
                if (!inside(j,p[i])) {
                    is_ok=false;
                    break;
                }
            }
        }
        if (!is_ok) {
            is_convex = false;
            pc[j] = false;
        } //break; }
    }

    if (is_convex) {
        return;
    }

    // Start from a point that is part of the convex hull of this polygon. The
    // leftmost point is, and the lowest one of these if there are several.
    int jstart = 0;
    for (j=1; j<np-1; j++) {
        if (p[j].x < p[jstart].x || (p[j].x == p[jstart].x && p[j].y < p[jstart].y)) {
            jstart = j;
        }
    }
    pp = new EGS_2DVector [np];
    for (j=0; j<np; j++) {
        pp[j] = p[(jstart+j)%(np-1)];
    }

    // the largest coordinate, for the rounding error of the points
    EGS_Float size = max(max(fabs(xmin),fabs(xmax)),max(fabs(ymin),fabs(ymax)));

    vector<EGS_2DVector> chull;
    vector<EGS_2DVector> ipol;
    vector<EGS_2DPolygon *> tmp_pol;
    chull.push_back(pp[0]);
    int nc=1;
    j=1;
    bool doing_chull=true;
    for (EGS_I64 loopCount=0; loopCount<=loopMax; ++loopCount) {
        if (loopCount == loopMax) {
            egsFatal("EGS_2DPolygon::EGS_2DPolygon: Too many iterations were required! Input may be invalid, or consider increasing loopMax.");
            return;
        }
        EGS_2DVector s(pp[j]-chull[nc-1]);
        EGS_2DVector sperp(-s.y,s.x);
        if (!ccw) {
            sperp *= (-1.);
        }
        EGS_Float slen = s.length();
        bool all_inside=true;
        for (int i=j+1; i<n; i++) {
            // points on the line may be outside of it by rounding
            EGS_2DVector v(pp[i]-chull[nc-1]);
            if (sperp*v < -epsilon*size*(slen+v.length())) {
                all_inside=false;
                break;
            }
        }
        if (all_inside) {
            if (!doing_chull) {
                ipol.push_back(pp[j]);
                // The hull has 3 points or more, unless sides cross.
                if ((int)ipol.size() >= np-1) {
                    egsFatal("EGS_2DPolygon::EGS_2DPolygon: some sides of the "
                             "polygon cross each other.\n");
                }
                EGS_2DPolygon *newp = new EGS_2DPolygon(ipol);
                tmp_pol.push_back(newp);
                ipol.clear();
            }
            doing_chull = true;
            chull.push_back(pp[j]);
            nc++;
        }
        else {
            if (doing_chull) {
                doing_chull = false;
                ipol.push_back(chull[nc-1]);
            }
            ipol.push_back(pp[j]);
        }
        j++;
        if (j >= n) {
            break;
        }
    }
    if (tmp_pol.empty()) {
        // All points are on the convex hull, so the polygon is convex and only
        // looks concave because of rounding.
        is_convex = true;
        for (j=0; j<np-1; j++) {
            pc[j] = true;
        }
        delete [] pp;
        return;
    }
    cpol = new EGS_2DPolygon(chull);
    ncut = tmp_pol.size();
    cut = new EGS_2DPolygon* [ncut];
    for (j=0; j<ncut; j++) {
        cut[j] = tmp_pol[j];
    }
    delete [] pp;
}
