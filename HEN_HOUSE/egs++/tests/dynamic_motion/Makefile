###############################################################################
#
#  EGSnrc egs++ makefile for the test of control points of dynamic objects
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build dynamic_motion_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: dynamic_motion_test$(EXE)

dynamic_motion_test$(EXE): dynamic_motion_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) dynamic_motion_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: dynamic_motion_test$(EXE)
	.$(DSEP)dynamic_motion_test$(EXE)

clean:
	$(REMOVE) dynamic_motion_test$(EXE)

.PHONY: all check clean
