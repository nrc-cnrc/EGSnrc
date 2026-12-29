###############################################################################
#
#  EGSnrc egs++ makefile for the coincident-boundary navigation test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build coincident_test
#      make check      run every case in cases/
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)
CASES = $(sort $(wildcard cases/*.egsinp))

all: coincident_test$(EXE)

coincident_test$(EXE): coincident_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) coincident_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

# One target per case, so that the recipe needs no shell loop. make stops at
# the first failing case; use "make -k check" to run them all.
CHECKS = $(CASES:.egsinp=.check)

check: $(CHECKS)
ifeq ($(strip $(CASES)),)
	$(error no cases found: run make from the directory of this Makefile)
endif

%.check: %.egsinp coincident_test$(EXE)
	.$(DSEP)coincident_test$(EXE) $<

clean:
	$(REMOVE) coincident_test$(EXE)

.PHONY: all check clean
