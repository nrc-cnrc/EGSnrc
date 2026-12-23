###############################################################################
#
#  EGSnrc egs++ makefile for the test of the Auger electrons in ENSDF comments
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build ensdf_augers_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: ensdf_augers_test$(EXE)

ensdf_augers_test$(EXE): ensdf_augers_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) ensdf_augers_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: ensdf_augers_test$(EXE)
	.$(DSEP)ensdf_augers_test$(EXE)

clean:
	$(REMOVE) ensdf_augers_test$(EXE)

.PHONY: all check clean
