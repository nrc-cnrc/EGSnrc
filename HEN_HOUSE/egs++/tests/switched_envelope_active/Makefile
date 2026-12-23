###############################################################################
#
#  EGSnrc egs++ makefile for the test of the active geometries of a switched envelope
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build switched_envelope_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: switched_envelope_test$(EXE)

switched_envelope_test$(EXE): switched_envelope_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) switched_envelope_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix) $(link2_prefix)egs_autoenvelope$(link2_suffix)

check: switched_envelope_test$(EXE)
	.$(DSEP)switched_envelope_test$(EXE)

clean:
	$(REMOVE) switched_envelope_test$(EXE)

.PHONY: all check clean
