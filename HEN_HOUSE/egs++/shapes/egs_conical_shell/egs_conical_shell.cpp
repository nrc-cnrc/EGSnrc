/*
###############################################################################
#
#  EGSnrc egs++ conical shell shape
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
#  egs_conical_shell was developed for the Carleton Laboratory for
#  Radiotherapy Physics.
#
###############################################################################
*/


/*! \file egs_conical_shell.cpp
    \brief a conical stack shell shape
    \author Randle Taylor (randle.taylor@gmail.com)
*/

#include "egs_conical_shell.h"
#include "egs_input.h"
#include "egs_functions.h"
#include <iostream>
#include <fstream>

static bool EGS_CONICAL_SHELL_LOCAL inputSet = false;
static shared_ptr<EGS_BlockInput> EGS_CONICAL_SHELL_LOCAL shapeBlockInput = make_shared<EGS_BlockInput>("shape");

CSSSLayer::CSSSLayer(EGS_Float t, EGS_Float rit, EGS_Float rot, EGS_Float rib,
                     EGS_Float rob, EGS_Float z, size_t layer_number):
    thick(t), ri_top(rit), ro_top(rot), ri_bot(rib), ro_bot(rob), zo(z) {

    if (!(thick > 0 && ri_top >= 0 && ri_bot >= 0 && ro_top >= ri_top &&
            ro_bot >= ri_bot && (ro_top > ri_top || ro_bot > ri_bot))) {
        egsFatal("egs_conical_shell: invalid dimensions for layer %zu. "
                 "Thickness = %g, top radii = %g %g, bottom radii = %g %g "
                 "(inner then outer).\n",
                 layer_number, thick, ri_top, ro_top, ri_bot, ro_bot);
    }

    o_slope = (ro_bot - ro_top)/thick;
    i_slope = (ri_bot - ri_top)/thick;

    // The direct method requires a cylinder, including a cylindrical annulus.
    const_width = ro_top == ro_bot && ri_top == ri_bot;
    vout = M_PI*thick*(ro_top*ro_top + ro_top*ro_bot + ro_bot*ro_bot)/3;
    vin  = M_PI*thick*(ri_top*ri_top + ri_top*ri_bot + ri_bot*ri_bot)/3;
    volume = vout - vin;

}

EGS_Vector CSSSLayer::getPoint(EGS_RandomGenerator *rndm) {

    EGS_Float r, z;

    if (const_width) {
        getRZEqualWidth(rndm, r, z);
    }
    else {
        getRZRejection(rndm, r, z);

    }

    EGS_Vector point = getPointInCircleAtZ(rndm, r, z);
    point.z += zo;
    return point;
}

void CSSSLayer::getRZEqualWidth(EGS_RandomGenerator *rndm, EGS_Float &r, EGS_Float &z) {

    z = thick*(rndm->getUniform());
    EGS_Float ri = getRiAtZ(z);
    EGS_Float ro = getRoAtZ(z);
    r = sqrt(ri*ri + (ro-ri)*(ro+ri)*rndm->getUniform());
}

void CSSSLayer::getRZRejection(EGS_RandomGenerator *rndm, EGS_Float &r, EGS_Float &z) {

    // Both the width and sum of radii are linear in z. Their separate
    // maxima bound the annular area divided by pi, even for a thin shell.
    const EGS_Float bound = max(ro_top-ri_top, ro_bot-ri_bot) *
                            max(ro_top+ri_top, ro_bot+ri_bot);
    EGS_Float ri, ro, area;
    do {
        z = thick*rndm->getUniform();
        ri = getRiAtZ(z);
        ro = getRoAtZ(z);
        area = (ro-ri)*(ro+ri);
    } while (bound*rndm->getUniform() >= area);
    r = sqrt(ri*ri + area*rndm->getUniform());

}


EGS_Vector CSSSLayer::getPointInCircleAtZ(EGS_RandomGenerator *rndm, EGS_Float r, EGS_Float z) {

    EGS_Float cphi, sphi;
    rndm->getAzimuth(cphi,sphi);
    return EGS_Vector(r*cphi, r*sphi, z);

};

EGS_Float CSSSLayer::getRoAtZ(EGS_Float z) {
    return o_slope*z+ro_top;
}

EGS_Float CSSSLayer::getRiAtZ(EGS_Float z) {
    return i_slope*z+ri_top;
}



/*! \brief Construct a concical shell with midpoint \a Xo */
EGS_ConicalShellStackShape::EGS_ConicalShellStackShape(const EGS_Vector &Xo, const string &Name, EGS_ObjectFactory *f):
    EGS_BaseShape(Name, f), layer_sampler(0), xo(Xo) {
    otype = "conicalShellStack";
    total_thick = 0;
};

/*! \brief Returns a random point within the conical shell. */
EGS_Vector EGS_ConicalShellStackShape::getPoint(EGS_RandomGenerator *rndm) {

    if (!layer_sampler) {
        egsFatal("egs_conical_shell: cannot sample a stack with no layers.\n");
        return EGS_Vector();
    }
    int lyr = layer_sampler->sample(rndm);
    CSSSLayer *layer = layers[lyr];
    EGS_Vector point = layer->getPoint(rndm);
    return xo + point;

};

void EGS_ConicalShellStackShape::addLayer(EGS_Float thick,
        EGS_Float ri_top, EGS_Float ro_top, EGS_Float ri_bot,EGS_Float ro_bot) {

    CSSSLayer *layer = new CSSSLayer(thick, ri_top, ro_top, ri_bot, ro_bot,
                                     total_thick, layers.size()+1);
    layers.push_back(layer);
    total_thick += thick;

    volumes.push_back(layer->volume);

    setLayerSampler();

}


void EGS_ConicalShellStackShape::addLayer(EGS_Float thick, EGS_Float ri_bot,EGS_Float ro_bot) {

    if (layers.empty()) {
        egsFatal("egs_conical_shell: the first layer requires 'top radii'.\n");
        return;
    }
    addLayer(thick, layers.back()->ri_bot, layers.back()->ro_bot, ri_bot, ro_bot);

}

void EGS_ConicalShellStackShape::setLayerSampler() {

    if (layer_sampler) {
        delete layer_sampler;
    }

    layer_sampler = new EGS_SimpleAliasTable(volumes.size(), &volumes[0]);
}


extern "C" {

    static void setInputs() {
        inputSet = true;

        setShapeInputs(shapeBlockInput);
        shapeBlockInput->getSingleInput("library")->setValues({"egs_conical_shell"});

        shapeBlockInput->addSingleInput("midpoint", false, "The midpoint of the conical shell, (x, y, z). Defaults to '0 0 0'.");

        auto blockPtr = shapeBlockInput->addBlockInput("layer");
        blockPtr->addSingleInput("thickness", true, "The thickness of the layer");
        blockPtr->addSingleInput("top radii", false, "Enter the outer radius alone (inner radius zero) or the inner and outer radius, in that order. If omitted after the first layer, use the previous bottom radii.");
        blockPtr->addSingleInput("bottom radii", true, "Enter the outer radius alone (inner radius zero) or the inner and outer radius, in that order.");
    }

    EGS_CONICAL_SHELL_EXPORT string getExample() {
        string example;
        example = {
            R"(
    # Example of egs_conical_shell
    #:start shape:
        library = egs_conical_shell
        midpoint = 0 0 -1
        :start layer:
            thickness = 0.5
            top radii = 0 1
            bottom radii = 0.5 2
        :stop layer:
        :start layer:
            thickness = 0.5
            bottom radii = 0.25 1
        :stop layer:
        :start layer:
            thickness = 0.5
            bottom radii = 0.5
        :stop layer:
        :start layer:
            thickness = 0.5
            bottom radii = 2
        :stop layer:
    :stop shape:
)"};
        return example;
    }

    EGS_CONICAL_SHELL_EXPORT shared_ptr<EGS_BlockInput> getInputs() {
        if(!inputSet) {
            setInputs();
        }
        return shapeBlockInput;
    }

    EGS_CONICAL_SHELL_EXPORT EGS_BaseShape *createShape(EGS_Input *input, EGS_ObjectFactory *f) {

        if (!input) {
            egsWarning("createShape(conicalShell): null input?\n");
            return 0;
        }


        vector<EGS_Float> xo;
        int err = input->getInput("midpoint", xo);
        if (err || xo.size() != 3) {
            xo.clear();
            xo.push_back(0);
            xo.push_back(0);
            xo.push_back(0);
        }

        EGS_ConicalShellStackShape *result = new EGS_ConicalShellStackShape(EGS_Vector(xo[0],xo[1],xo[2]));
        result->setName(input);

        EGS_Input *layer;
        int nl = 0;
        while ((layer = input->takeInputItem("layer"))) {
            ++nl;
            vector<EGS_Float> rtop, rbot;
            EGS_Float thick;
            err = layer->getInput("thickness", thick);
            if (err) {
                egsWarning(
                    "createShape(EGS_ConicalShellStackShape): missing 'thickness'"
                    " input for layer %d\n  --> layer ignored\n", nl
                );
            }
            else {

                err = layer->getInput("top radii",rtop);
                if (err && !result->hasLayers()) {
                    egsWarning("egs_conical_shell: layer %d requires 'top radii' "
                               "because no previous layer was accepted.\n", nl);
                }
                else {
                    err=0;
                }

                int err1 = layer->getInput("bottom radii",rbot);
                if (err1) {
                    egsWarning("egs_conical_shell: missing 'bottom radii' input for layer %d\n",nl);
                }
                if (err || err1) {
                    egsWarning("  --> layer ignored\n");
                }
                else {

                    EGS_Float rit, rot, rib, rob;
                    if (rbot.size() < 2) {
                        rib = 0;
                        rob = rbot[0];
                    }
                    else {
                        rib = rbot[0];
                        rob = rbot[1];
                    }

                    if (rtop.size() == 0) {
                        result->addLayer(thick, rib, rob);
                    }
                    else if (rtop.size() < 2) {
                        rit = 0;
                        rot = rtop[0];
                        result->addLayer(thick, rit, rot, rib, rob);
                    }
                    else {
                        rit = rtop[0];
                        rot = rtop[1];
                        result->addLayer(thick, rit, rot, rib, rob);
                    }
                }
            }
            delete layer;
        }

        if (!result->hasLayers()) {
            egsWarning("egs_conical_shell: no valid layers in the shape.\n");
            delete result;
            return 0;
        }
        return result;
    }

}
