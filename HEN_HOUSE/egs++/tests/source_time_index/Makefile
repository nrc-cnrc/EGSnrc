###############################################################################
#
#  EGSnrc egs++ makefile for the test of the time index of sources
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ and iaea_phsp libraries built):
#      make            build source_time_index_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine) -I$(HEN_HOUSE)iaea_phsp

all: source_time_index_test$(EXE)

source_time_index_test$(EXE): source_time_index_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) source_time_index_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix) $(link2_prefix)iaea_phsp$(link2_suffix)

check: source_time_index_test$(EXE)
	.$(DSEP)source_time_index_test$(EXE)

clean:
	$(REMOVE) source_time_index_test$(EXE)

.PHONY: all check clean
