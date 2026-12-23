###############################################################################
#
#  EGSnrc egs++ makefile for the test of union geometry priorities
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build union_priority_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: union_priority_test$(EXE)

union_priority_test$(EXE): union_priority_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) union_priority_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: union_priority_test$(EXE)
	.$(DSEP)union_priority_test$(EXE)

clean:
	$(REMOVE) union_priority_test$(EXE)

.PHONY: all check clean
