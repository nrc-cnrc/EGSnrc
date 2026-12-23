###############################################################################
#
#  EGSnrc egs++ makefile for the test of compact indexing material properties
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build compact_properties_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: compact_properties_test$(EXE)

compact_properties_test$(EXE): compact_properties_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) compact_properties_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: compact_properties_test$(EXE)
	.$(DSEP)compact_properties_test$(EXE)

clean:
	$(REMOVE) compact_properties_test$(EXE)

.PHONY: all check clean
