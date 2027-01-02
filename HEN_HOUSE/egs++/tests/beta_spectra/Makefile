###############################################################################
#
#  EGSnrc egs++ makefile for the test of beta spectra
#
#  Usage (EGS_CONFIG, HEN_HOUSE and EGS_HOME set, egs++ libraries built):
#      make            build beta_spectra_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)egs++$(DSEP)sources$(DSEP)egs_radionuclide_source -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: beta_spectra_test$(EXE)

beta_spectra_test$(EXE): beta_spectra_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) beta_spectra_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: beta_spectra_test$(EXE)
	.$(DSEP)beta_spectra_test$(EXE)

clean:
	$(REMOVE) beta_spectra_test$(EXE)

.PHONY: all check clean
