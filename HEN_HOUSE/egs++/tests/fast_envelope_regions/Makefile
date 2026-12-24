###############################################################################
#
#  EGSnrc egs++ makefile for the test of the regions of a fast envelope
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build fast_envelope_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: fast_envelope_test$(EXE)

fast_envelope_test$(EXE): fast_envelope_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) fast_envelope_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: fast_envelope_test$(EXE)
	.$(DSEP)fast_envelope_test$(EXE)

clean:
	$(REMOVE) fast_envelope_test$(EXE)

.PHONY: all check clean
