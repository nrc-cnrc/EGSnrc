/*
###############################################################################
#
#  EGSnrc egs++ base source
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


/*! \file egs_base_source.cpp
 *  \brief EGS_BaseSource implementation
 *  \IK
 *
 *  Also constructs a static typed object factory used to manage particle
 *  sources created so far.
 */

#include "egs_base_source.h"
#include "egs_application.h"
#include "egs_input.h"

EGS_BaseSimpleSource::EGS_BaseSimpleSource(EGS_Input *input,
        EGS_ObjectFactory *f) : EGS_BaseSource(input,f), q(0), s(0), count(0) {
    int Q;
    int err = input->getInput("charge",Q);
    if (!err) {
        q = Q;
    }
    s = EGS_BaseSpectrum::createSpectrum(input);
    if (!s) egsWarning("EGS_BaseSimpleSource::EGS_BaseSimpleSource:\n"
                           "    no spectrum was defined\n");
}

static EGS_LOCAL EGS_TypedObjectFactory<EGS_BaseSource>
source_creator(string("egs++/dso/")+CONFIG_NAME,"EGS_BaseSource");

EGS_BaseSource *EGS_BaseSource::createSource(EGS_Input *i) {
    EGS_Object *o;
    EGS_Input *definition = i ? i->getInputItem("source definition") : 0;
    if (i && i->isA("source") && !definition) {
        // the definition of a single source, inside of another source
        o = source_creator.createSingleObject(i,"createSource",true);
    }
    else {
        o = source_creator.createObjects(i,"source definition",
                                         "source","simulation source","createSource",true);
    }
    delete definition;
    return dynamic_cast<EGS_BaseSource *>(o);
}

EGS_I64 EGS_BaseSource::getNextParticleFrom(EGS_BaseSource *s,
        EGS_RandomGenerator *rndm, int &q, int &latch, EGS_Float &E,
        EGS_Float &wt, EGS_Vector &x, EGS_Vector &u) {
    EGS_Application *app = EGS_Application::activeApplication();
    if (app) {
        app->setTimeIndex(-1);
    }
    EGS_I64 c = s->getNextParticle(rndm,q,latch,E,wt,x,u);
    EGS_Float time = s->getTimeIndex();
    if (time < 0 && app) {
        // a dynamic shape sets the time index of the simulation source
        time = app->getTimeIndex();
    }
    setTimeIndex(time);
    return c;
}

EGS_BaseSource *EGS_BaseSource::getSource(const string &Name) {
    EGS_Object *o = source_creator.getObject(Name);
    if (!o) {
        return 0;
    }
    EGS_BaseSource *s = dynamic_cast<EGS_BaseSource *>(o);
    if (s) {
        return s;
    }
    egsWarning("EGS_BaseSource::getSource(): dynamic cast failed?\n"
               "  Object named %s is of type %s. Trying simple cast\n",
               Name.c_str(),o->getObjectType().c_str());
    return (EGS_BaseSource *)o;
}

void EGS_BaseSource::addKnownSource(EGS_BaseSource *o) {
    if (o) egsInformation("Adding known source of type %s\n",
                              o->getObjectType().c_str());
    source_creator.addKnownObject(o);
}

void EGS_BaseSource::addKnownTypeId(const char *tid) {
    source_creator.addKnownTypeId(tid);
}
