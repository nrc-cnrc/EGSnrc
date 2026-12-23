###############################################################################
#
#  EGSnrc egs++ makefile for the test of hownear of a plane set asked from outside
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build iplanes_hownear_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: iplanes_hownear_test$(EXE)

iplanes_hownear_test$(EXE): iplanes_hownear_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) iplanes_hownear_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: iplanes_hownear_test$(EXE)
	.$(DSEP)iplanes_hownear_test$(EXE)

clean:
	$(REMOVE) iplanes_hownear_test$(EXE)

.PHONY: all check clean
