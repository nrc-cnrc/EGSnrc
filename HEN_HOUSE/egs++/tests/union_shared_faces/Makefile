###############################################################################
#
#  EGSnrc egs++ makefile for the test of unions of geometries that share a face
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build union_faces_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: union_faces_test$(EXE)

union_faces_test$(EXE): union_faces_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) union_faces_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: union_faces_test$(EXE)
	.$(DSEP)union_faces_test$(EXE)

clean:
	$(REMOVE) union_faces_test$(EXE)

.PHONY: all check clean
