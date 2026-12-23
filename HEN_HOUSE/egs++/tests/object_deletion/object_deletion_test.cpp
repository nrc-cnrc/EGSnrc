/*
###############################################################################
#
#  EGSnrc egs++ test: deletion of objects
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
*/

/*
 * An object, for instance a source, must not be deleted as long as another one
 * uses it. The test checks the order and number of deletions
 *
 *  - by an object factory at the end of a program,
 *  - of sources that share a base source,
 *  - of valid and invalid sources that use a shape or a base source.
 *
 * Exit status 0 if all cases pass.
 */

#include "egs_application.h"
#include "egs_base_geometry.h"
#include "egs_base_source.h"
#include "egs_input.h"
#include "egs_object_factory.h"
#include "egs_rndm.h"
#include "egs_shapes.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

using namespace std;

// Names of the deleted objects. Never destroyed itself, because the factory of the
// sources deletes its objects after the end of main().
static multiset<string> &deleted = *new multiset<string>;
static bool used_after_deletion;

// An object that uses other objects
class User : public EGS_Object {
public:
    User(const string &name, const vector<User *> &others) : EGS_Object(name) {
        for (User *o : others) {
            o->ref();
            used.push_back({o, o->getObjectName()});
        }
    };
    ~User() {
        for (auto &u : used) {
            if (deleted.count(u.second)) {
                used_after_deletion = true;
            }
            else {
                EGS_Object::deleteObject(u.first);
            }
        }
        deleted.insert(name);
    };
private:
    vector<pair<User *,string> > used;
};

// A factory with these objects, which are added in the order of their creation
class Factory {
public:
    Factory() : factory(new EGS_ObjectFactory("egs++")) {
        deleted.clear();
        used_after_deletion = false;
    };
    User *add(const string &name, const vector<User *> &others) {
        User *o = new User(name, others);
        factory->addObject(o, true);
        return o;
    };
    // Deletes the factory. Is every object deleted at most once, and not used after that?
    bool isDeletedSafely() {
        delete factory;
        for (const string &name : deleted) {
            if (deleted.count(name) > 1) {
                return false;
            }
        }
        return !used_after_deletion;
    };
private:
    EGS_ObjectFactory *factory;
};

// A source without a spectrum that records its deletion
class TestSource : public EGS_BaseSource {
public:
    TestSource() : EGS_BaseSource() {
        otype = "test_source";
    };
    ~TestSource() {
        deleted.insert(name);
    };
    EGS_Object *createObject(EGS_Input *input) {
        TestSource *source = new TestSource;
        source->setName(input);
        return source;
    };
    EGS_I64 getNextParticle(EGS_RandomGenerator *, int &, int &, EGS_Float &,
                            EGS_Float &, EGS_Vector &, EGS_Vector &) {
        return 0;
    };
    EGS_Float getEmax() const {
        return 1;
    };
    EGS_Float getFluence() const {
        return 1;
    };
};

static int nfail = 0;

static void report(const string &name, bool ok) {
    nfail += !ok;
    printf("%-48s %s\n", name.c_str(), ok ? "ok" : "FAILED");
    fflush(stdout);
}

static string source(const string &name, const string &content) {
    return ":start source:\nname = " + name + "\n" + content + "\n:stop source:\n";
}

// The number of objects that use this one
static int uses(EGS_Object *o) {
    int n = o->ref() - 1;
    o->deref();
    return n;
}

// Creates sources and returns the one with this name
static EGS_BaseSource *createSource(const string &sources, const string &name) {
    EGS_Input input;
    string content = ":start source definition:\n" + sources + "simulation source = " + name +
                     "\n:stop source definition:\n";
    input.setContentFromString(content);
    return EGS_BaseSource::createSource(&input);
}

// Two sources use the same base source, a collection uses both. This is deleted
// as at the end of a simulation.
static void checkSharedBase(const string &kind, const string &content) {
    string base = "base_" + kind, input_string =
                      source(base, "type = test_source") +
                      source("transformed_" + kind, "library = egs_transformed_source\nsource name = " + base) +
                      source(kind, content + "\nbase source = " + base) +
                      source("collection_" + kind, "library = egs_source_collection\nweights = 1 1\nsource names = transformed_" +
                             kind + " " + kind);
    EGS_BaseSource *collection = createSource(input_string, "collection_" + kind), *s = EGS_BaseSource::getSource(base);
    int n = s ? uses(s) : 0;
    report(kind + " source, uses of the shared base source", collection && n == 2);
    bool ok = n == 2;
    if (ok) {
        deleted.clear();
        collection->ref();
        EGS_Object::deleteObject(collection);
        ok = deleted.count(base) == 1;
    }
    report(kind + " source, deletion of the shared base source", ok);
}

// A source uses a shape n times, and not any more after it is deleted. An invalid
// source, here without a spectrum, does not use it at all.
static void checkShape(const string &kind, const string &content, int n = 1) {
    static EGS_BaseShape *shape = 0;
    if (!shape) {
        EGS_Input input;
        string s = "library = egs_circle\nname = circle\nradius = 1\n";
        input.setContentFromString(s);
        shape = EGS_BaseShape::createShape(&input);
        // Used often enough by the test that no source can delete it
        for (int i = 0; i < 100; i++) {
            shape->ref();
        }
    }
    const string spectrum = "\n:start spectrum:\ntype = monoenergetic\nenergy = 1\n:stop spectrum:";
    int before = uses(shape);
    EGS_BaseSource *s = createSource(source(kind, content + spectrum), kind);
    bool ok = s && uses(shape) == before + n;
    if (s) {
        s->ref();
        EGS_Object::deleteObject(s);
    }
    report(kind + " source, shape", ok && uses(shape) == before);
    before = uses(shape);
    s = createSource(source("invalid_" + kind, content), "invalid_" + kind);
    report("invalid " + kind + " source, shape", !s && uses(shape) == before);
}

int main(int, char **argv) {

    const char *hen_house = getenv("HEN_HOUSE");
    const char *args[] = {argv[0], "-e", ".", "-H", hen_house ? hen_house : "."};
    EGS_Application app(5, (char **)args);

    for (int n = 1; n <= 6; n++) {
        Factory f;
        User *o = f.add("0", {});
        for (int i = 1; i <= n; i++) {
            o = f.add(to_string(i), {o});
        }
        report("object inside of " + to_string(n) + (n > 1 ? " others" : " other"), f.isDeletedSafely());
    }
    {
        Factory f;
        User *a = f.add("a", {}), *b = f.add("b", {a}), *c = f.add("c", {a}), *d = f.add("d", {b, c});
        f.add("e", {d, a});
        bool ok = f.isDeletedSafely();
        report("object inside of several others", ok && deleted.size() == 4);
    }

    EGS_BaseSource::addKnownSource(new TestSource);
    checkSharedBase("dynamic", "library = egs_dynamic_source\n:start motion:\n"
                    "control point = 0 0 0 0 0 0 0 0\ncontrol point = 1 0 0 0 0 0 0 1\n:stop motion:");
    checkSharedBase("radionuclide", "library = egs_radionuclide_source\n:start spectrum:\ntype = radionuclide\n"
                    "nuclide = Co-60\natomic relaxations = off\n:stop spectrum:");

    // Without control points
    EGS_BaseSource *base = createSource(source("base", "type = test_source"), "base"),
                    *invalid = createSource(source("invalid_dynamic", "library = egs_dynamic_source\nbase source = base"),
                                            "invalid_dynamic");
    report("invalid dynamic source, base source", base && !invalid && EGS_BaseSource::getSource("base") == base);

    EGS_Input input;
    string box = ":start geometry definition:\n:start geometry:\nlibrary = egs_box\nname = box\nbox size = 5\n"
                 ":stop geometry:\nsimulation geometry = box\n:stop geometry definition:\n";
    input.setContentFromString(box);
    EGS_BaseGeometry::createGeometry(&input)->ref();
    checkShape("isotropic", "library = egs_isotropic_source\ncharge = 0\nshape name = circle");
    checkShape("parallel", "library = egs_parallel_beam\ncharge = 0\nshape name = circle");
    checkShape("fano", "library = egs_fano_source\ncharge = 0\nshape name = circle\ngeometry = box\nmax mass density = 1");
    checkShape("collimated", "library = egs_collimated_source\ncharge = 0\nsource shape name = circle\n"
               "target shape name = circle", 2);

    printf(nfail ? "Some cases FAILED\n" : "All cases passed\n");
    return nfail ? 1 : 0;
}
