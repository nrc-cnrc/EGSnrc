###############################################################################
#
#  EGSnrc egs++ makefile for the test of a CD geometry with an empty base region
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build empty_region_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: empty_region_test$(EXE)

empty_region_test$(EXE): empty_region_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) empty_region_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: empty_region_test$(EXE)
	.$(DSEP)empty_region_test$(EXE)

clean:
	$(REMOVE) empty_region_test$(EXE)

.PHONY: all check clean
