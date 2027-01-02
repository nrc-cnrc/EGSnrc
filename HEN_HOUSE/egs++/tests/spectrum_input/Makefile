###############################################################################
#
#  EGSnrc egs++ makefile for the test of the spectrum input
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build spectrum_input_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: spectrum_input_test$(EXE)

spectrum_input_test$(EXE): spectrum_input_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) spectrum_input_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: spectrum_input_test$(EXE)
	.$(DSEP)spectrum_input_test$(EXE)

clean:
	$(REMOVE) spectrum_input_test$(EXE)

.PHONY: all check clean
