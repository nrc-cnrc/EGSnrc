###############################################################################
#
#  EGSnrc egs++ makefile for the test of energy deposited by the source
#
#  Usage (EGS_CONFIG, HEN_HOUSE and EGS_HOME set, egs++ libraries built):
#      make            build source_energy_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: source_energy_test$(EXE)

source_energy_test$(EXE): source_energy_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) source_energy_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: source_energy_test$(EXE)
	.$(DSEP)source_energy_test$(EXE)

clean:
	$(REMOVE) source_energy_test$(EXE)

.PHONY: all check clean
