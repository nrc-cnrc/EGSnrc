/*
###############################################################################
#
#  EGSnrc egs++ dynamic source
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
#  Author:         Blake Walters, 2017
#
#  Contributors:    Alexandre Demelo
#                   Hannah Gallop
#
###############################################################################
*/


/*! \file egs_dynamic_source.cpp
 *  \brief A dynamic source
 *  \BW
 */

#include "egs_dynamic_source.h"
#include "egs_input.h"

static bool EGS_DYNAMIC_SOURCE_LOCAL inputSet = false;

EGS_DynamicSource::EGS_DynamicSource(EGS_Input *input,
                                     EGS_ObjectFactory *f) : EGS_BaseSource(input,f), source(0), valid(true) {
    EGS_Input *isource = input->takeInputItem("source",false);
    if (isource) {
        source = EGS_BaseSource::createSource(isource);
        delete isource;
    }
    if (!source) {
        string sname;
        int err = input->getInput("base source",sname);
        if (err) {
            err = input->getInput("source name",sname);
            if (err) {
                egsWarning("EGS_DynamicSource: missing/wrong inline source "
                        "definition and missing wrong 'base source' input\n");
                return;
            }
        }

        source = EGS_BaseSource::getSource(sname);
        if (!source) egsWarning("EGS_DynamicSource: base source %s"
            " does not exist\n",sname.c_str());
    }
    //now read inputs relevant to dynamic source
    //see if user wants to synchronize source with time read from
    //iaea phsp or beam simulation source
    vector<string> sync_options;
    sync_options.push_back("no");
    sync_options.push_back("yes");
    sync = input->getInput("synchronize motion",sync_options,0);
    if (sync && source->getObjectType()!="IAEA_PhspSource" &&
            source->getObjectType()!="EGS_BeamSource") {
        egsWarning("EGS_DynamicSource: source motion can only be synchronized with a source of type iaea_phsp_source or egs_beam_source.\n  Will not synchronize.\n");
        sync = false;
    }

    //get control points
    EGS_Input *dyninp = input->takeInputItem("motion");
    if (dyninp) {
        //get control points
        ncpts=0;
        vector<EGS_Float> point;
        EGS_ControlPoint cpt;
        stringstream itos;
        int err;
        int icpts=1;
        itos << icpts;

        string inputTag = "control point";
        string inputTag_backCompat = "control point " + itos.str();
        EGS_Input *currentInput;

        while (true) {
            currentInput = dyninp->takeInputItem(inputTag);
            if (!currentInput || currentInput->getInput(inputTag, point)) {
                currentInput = dyninp->takeInputItem(inputTag_backCompat);
                if (!currentInput || currentInput->getInput(inputTag_backCompat, point)) {
                    delete currentInput;
                    break;
                }
            }
            delete currentInput;

            if (point.size()!=8) {
                egsWarning("EGS_DynamicSource: control point %i does not specify 8 values.\n",icpts);
                valid = false;
            }
            else {
                if (ncpts>0 && point[7] < cpts[ncpts-1].time) {
                    egsWarning("EGS_DynamicSource: time index of control point %i < time index of control point %i\n",icpts,ncpts);
                    valid = false;
                }
                else if (point[7] < 0.) {
                    egsWarning("EGS_DynamicSource: time index of control point %i < 0.0\n",icpts);
                    valid = false;
                }
                else {
                    ncpts++;
                    //set cpt values
                    cpt.iso = EGS_Vector(point[0],point[1],point[2]);
                    cpt.dsource = point[3];
                    cpt.theta = point[4];
                    cpt.phi = point[5];
                    cpt.phicol = point[6];
                    cpt.time = point[7];
                    //add it to the vector of control points
                    cpts.push_back(cpt);
                    icpts++;
                    itos.str("");
                    itos << icpts;
                    inputTag_backCompat = "control point " + itos.str();
                }
            }
        }
        if (ncpts<=1) {
            egsWarning("EGS_DynamicSource: not enough or missing control points.\n");
            valid = false;
        }
        else if (cpts[ncpts-1].time == 0.0) {
            egsWarning("EGS_DynamicSource: time index of last control point = 0.  Something's wrong.\n");
            valid = false;
        }
        else if (cpts[0].time == cpts[ncpts-1].time) {
            egsWarning("EGS_DynamicSource: all control points have the same time index.\n");
            valid = false;
        }
        else {
            //normalize time index to max. value
            for (int i=0; i<=ncpts-1; i++) {
                cpts[i].time /= cpts[ncpts-1].time;
            }
        }
    }
    else {
        egsWarning("EGS_DynamicSource: no control points input.\n");
        valid = false;
    }
    setUp();
}

void EGS_DynamicSource::setUp() {
    //most setup done in constructor
    otype="EGS_DynamicSource";
    if (!isValid()) {
        description = "Invalid dynamic source";
    }
    else {
        description = "Dynamic source based on\n";
        description += source->getSourceDescription();
        if (sync) {
            description += "\n Source will be synched with time values read in (if available).";
        }
    }
}

//actually select the rotation coordinates for the incident particle
int EGS_DynamicSource::getCoord(EGS_Float rand, EGS_ControlPoint &ipt) {
    // particles before the first control point are left out
    if (rand < cpts[0].time) {
        return 1;
    }
    if (rand > cpts[ncpts-1].time+epsilon) {
        egsWarning("EGS_DynamicSource: could not locate control point.\n");
        return 1;
    }
    // the time index is between control points iindex-1 and iindex
    int iindex=1;
    while (iindex<ncpts-1 && rand>cpts[iindex].time) {
        iindex++;
    }
    // the two control points can have the same time index
    EGS_Float interval = cpts[iindex].time-cpts[iindex-1].time;
    EGS_Float factor = interval>0 ? (rand-cpts[iindex-1].time)/interval : 1;
    ipt.iso.x=cpts[iindex-1].iso.x+ (cpts[iindex].iso.x-cpts[iindex-1].iso.x)*factor;
    ipt.iso.y=cpts[iindex-1].iso.y+ (cpts[iindex].iso.y-cpts[iindex-1].iso.y)*factor;
    ipt.iso.z=cpts[iindex-1].iso.z+ (cpts[iindex].iso.z-cpts[iindex-1].iso.z)*factor;
    ipt.dsource=cpts[iindex-1].dsource+ (cpts[iindex].dsource-cpts[iindex-1].dsource)*factor;
    ipt.theta=cpts[iindex-1].theta+ (cpts[iindex].theta-cpts[iindex-1].theta)*factor;
    ipt.phi=cpts[iindex-1].phi+ (cpts[iindex].phi-cpts[iindex-1].phi)*factor;
    ipt.phicol=cpts[iindex-1].phicol+ (cpts[iindex].phicol-cpts[iindex-1].phicol)*factor;
    return 0;
};

/**
* @brief Check if the simulation source contains time indices.
*
* @param hasdynamic Boolean flag to indicate if time indices are included in particles returned by the source.
*/
void EGS_DynamicSource::containsDynamic(bool &hasdynamic) {
    hasdynamic = true;
}

extern "C" {

    static void setInputs() {
        inputSet = true;

        setBaseSourceInputs(false, false);

        srcBlockInput->getSingleInput("library")->setValues({"egs_dynamic_source"});

        // Format:name, isRequired, description, vector string of allowed
        srcBlockInput->addSingleInput("base source", true, "The name of a previously defined source");
        srcBlockInput->addSingleInput("synchronize motion", false, "Whether or not to synchronize with time indices in original 'base source'. Does not impact egs_dynamic_geometry.", {"yes", "no"});

        auto motionPtr = srcBlockInput->addBlockInput("motion");
        motionPtr->addSingleInput("control point", false, "xiso(1) yiso(1) ziso(1) dsource(1) theta(1) phi(1) phicol(1) mu(1)");
    }

    EGS_DYNAMIC_SOURCE_EXPORT string getExample() {
        string example;
        example = {
            R"(
    # Example of egs_dynamic_source
    #:start source:
        library = egs_dynamic_source
        name = my_source
        base source = orig_source
        # Source orig_source must already be defined
        # Units in cm and degrees
        :start motion:
            control point = 0 0 0 100 0 0 0 0
            control point = 0 0 0 100 360 0 0 0.5
            control point = 0 0 0 100 90 0 0 0.5
            control point = 0 0 0 100 90 360 0 1.0
        :stop motion:
    :stop source:
)"};
        return example;
    }

    EGS_DYNAMIC_SOURCE_EXPORT shared_ptr<EGS_BlockInput> getInputs() {
        if(!inputSet) {
            setInputs();
        }
        return srcBlockInput;
    }

    EGS_DYNAMIC_SOURCE_EXPORT EGS_BaseSource *createSource(EGS_Input *input,
            EGS_ObjectFactory *f) {
        return
            createSourceTemplate<EGS_DynamicSource>(input,f,"dynamic source");
    }

}
