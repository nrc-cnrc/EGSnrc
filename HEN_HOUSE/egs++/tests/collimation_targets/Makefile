###############################################################################
#
#  EGSnrc egs++ makefile for the test of shapes as targets of a collimated source
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build collimation_target_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: collimation_target_test$(EXE)

collimation_target_test$(EXE): collimation_target_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) collimation_target_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: collimation_target_test$(EXE)
	.$(DSEP)collimation_target_test$(EXE)

clean:
	$(REMOVE) collimation_target_test$(EXE)

.PHONY: all check clean
