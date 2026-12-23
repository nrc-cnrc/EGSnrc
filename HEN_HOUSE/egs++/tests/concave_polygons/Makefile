###############################################################################
#
#  EGSnrc egs++ makefile for the test of concave polygons
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build concave_polygon_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: concave_polygon_test$(EXE)

concave_polygon_test$(EXE): concave_polygon_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) concave_polygon_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: concave_polygon_test$(EXE)
	.$(DSEP)concave_polygon_test$(EXE)

clean:
	$(REMOVE) concave_polygon_test$(EXE)

.PHONY: all check clean
