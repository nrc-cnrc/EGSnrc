###############################################################################
#
#  EGSnrc egs++ makefile for the test of the deletion of objects
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build object_deletion_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

all: object_deletion_test$(EXE)

object_deletion_test$(EXE): object_deletion_test.cpp $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) object_deletion_test.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: object_deletion_test$(EXE)
	.$(DSEP)object_deletion_test$(EXE)

clean:
	$(REMOVE) object_deletion_test$(EXE)

.PHONY: all check clean
