###############################################################################
#
#  EGSnrc egs++ makefile for the region placement tests
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build region_placement_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: region_placement_test$(EXE)

region_placement_test$(EXE): region_placement_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) region_placement_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: region_placement_test$(EXE)
	.$(DSEP)region_placement_test$(EXE)

clean:
	$(REMOVE) region_placement_test$(EXE)

.PHONY: all check clean
