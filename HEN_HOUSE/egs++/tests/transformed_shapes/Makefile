###############################################################################
#
#  EGSnrc egs++ makefile for the test of transformations of shapes
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build transformed_shape_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: transformed_shape_test$(EXE)

transformed_shape_test$(EXE): transformed_shape_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) transformed_shape_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: transformed_shape_test$(EXE)
	.$(DSEP)transformed_shape_test$(EXE)

clean:
	$(REMOVE) transformed_shape_test$(EXE)

.PHONY: all check clean
