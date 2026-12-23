###############################################################################
#
#  EGSnrc egs++ makefile for the test of shapes and geometries with a tilted axis
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build tilted_axis_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: tilted_axis_test$(EXE)

tilted_axis_test$(EXE): tilted_axis_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) tilted_axis_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: tilted_axis_test$(EXE)
	.$(DSEP)tilted_axis_test$(EXE)

clean:
	$(REMOVE) tilted_axis_test$(EXE)

.PHONY: all check clean
