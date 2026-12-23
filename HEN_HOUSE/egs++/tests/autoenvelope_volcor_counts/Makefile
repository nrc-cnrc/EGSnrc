###############################################################################
#
#  EGSnrc egs++ makefile for the egs_autoenvelope volume count test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ and egs_autoenvelope built):
#      make            build volcor_counts_test
#      make check      run every case in cases/ (the large one takes a few minutes)
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)
CASES = $(sort $(wildcard cases/*.egsinp))

all: volcor_counts_test$(EXE)

volcor_counts_test$(EXE): volcor_counts_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) volcor_counts_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

# One target per case, so that the recipe needs no shell loop. make stops at
# the first failing case; use "make -k check" to run them all.
CHECKS = $(CASES:.egsinp=.check)

check: $(CHECKS)
ifeq ($(strip $(CASES)),)
	$(error no cases found: run make from the directory of this Makefile)
endif

%.check: %.egsinp volcor_counts_test$(EXE)
	.$(DSEP)volcor_counts_test$(EXE) $<

clean:
	$(REMOVE) volcor_counts_test$(EXE)

.PHONY: all check clean
