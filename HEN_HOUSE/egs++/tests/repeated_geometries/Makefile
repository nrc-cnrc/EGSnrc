###############################################################################
#
#  EGSnrc egs++ makefile for the repeated geometry tests
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build repeated_geometry_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: repeated_geometry_test$(EXE)

repeated_geometry_test$(EXE): repeated_geometry_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) repeated_geometry_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: repeated_geometry_test$(EXE)
	.$(DSEP)repeated_geometry_test$(EXE)

clean:
	$(REMOVE) repeated_geometry_test$(EXE)

.PHONY: all check clean
