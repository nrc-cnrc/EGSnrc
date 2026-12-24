###############################################################################
#
#  EGSnrc egs++ makefile for the egs_autoenvelope region-discovery test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ and egs_autoenvelope built):
#      make            build discovery_test
#      make check      run every case in cases/
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)
CASES = $(sort $(wildcard cases/*.egsinp))

all: discovery_test$(EXE)

discovery_test$(EXE): discovery_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) discovery_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

# One target per case, so that the recipe needs no shell loop. make stops at
# the first failing case; use "make -k check" to run them all.
CHECKS = $(CASES:.egsinp=.check)

check: $(CHECKS)
ifeq ($(strip $(CASES)),)
	$(error no cases found: run make from the directory of this Makefile)
endif

%.check: %.egsinp discovery_test$(EXE)
	.$(DSEP)discovery_test$(EXE) $<

# the cases that read a volume correction file need the case that writes it
cases/i2_read_file_without_shape.check: cases/i1_write_file_with_superset.check
cases/j2_read_sampled_file_with_shape.check cases/j3_read_sampled_file_without_shape.check: cases/j1_write_file_no_superset.check

clean:
	$(REMOVE) discovery_test$(EXE) rt_superset.autoenv.volcor rt_sampled.autoenv.volcor

.PHONY: all check clean
