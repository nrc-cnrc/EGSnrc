###############################################################################
#
#  EGSnrc egs++ makefile for the conical shell distribution test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build shell_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

SHAPE = ..$(DSEP)..$(DSEP)shapes$(DSEP)egs_conical_shell

all: shell_test$(EXE)

shell_test$(EXE): shell_test.cpp $(SHAPE)$(DSEP)egs_conical_shell.cpp $(SHAPE)$(DSEP)egs_conical_shell.h $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) -DBUILD_CONICAL_SHELL_DLL shell_test.cpp $(SHAPE)$(DSEP)egs_conical_shell.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: shell_test$(EXE)
	.$(DSEP)shell_test$(EXE)

clean:
	$(REMOVE) shell_test$(EXE)

.PHONY: all check clean
