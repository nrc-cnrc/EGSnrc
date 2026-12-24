###############################################################################
#
#  EGSnrc egs++ makefile for the test of the radionuclide source
#
#  Usage (EGS_CONFIG, HEN_HOUSE and EGS_HOME set, egs++ libraries built):
#      make            build radionuclide_source_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: radionuclide_source_test$(EXE)

radionuclide_source_test$(EXE): radionuclide_source_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) radionuclide_source_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: radionuclide_source_test$(EXE)
	.$(DSEP)radionuclide_source_test$(EXE)

clean:
	$(REMOVE) radionuclide_source_test$(EXE)

.PHONY: all check clean
