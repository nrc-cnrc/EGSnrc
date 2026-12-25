###############################################################################
#
#  EGSnrc egs++ makefile for the test of the charge option
#
#  Usage (EGS_CONFIG, HEN_HOUSE and EGS_HOME set, egs++ libraries built):
#      make            build radionuclide_charge_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: radionuclide_charge_test$(EXE)

radionuclide_charge_test$(EXE): radionuclide_charge_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) radionuclide_charge_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: radionuclide_charge_test$(EXE)
	.$(DSEP)radionuclide_charge_test$(EXE)

clean:
	$(REMOVE) radionuclide_charge_test$(EXE)

.PHONY: all check clean
