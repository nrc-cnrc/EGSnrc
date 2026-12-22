###############################################################################
#
#  EGSnrc egs++ makefile for the ring and shell sampling test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build sampling_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

SHAPES = ..$(DSEP)..$(DSEP)shapes$(DSEP)
SHAPE = $(SHAPES)egs_spherical_shell
CIRCLES = $(SHAPES)egs_circle$(DSEP)egs_circle.h \
          $(SHAPES)egs_circle_perpendicular$(DSEP)egs_circle_perpendicular.h

all: sampling_test$(EXE)

sampling_test$(EXE): sampling_test.cpp $(SHAPE)$(DSEP)egs_spherical_shell.cpp $(SHAPE)$(DSEP)egs_spherical_shell.h $(CIRCLES) $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) -DBUILD_SPHERICAL_SHELL_DLL sampling_test.cpp $(SHAPE)$(DSEP)egs_spherical_shell.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: sampling_test$(EXE)
	.$(DSEP)sampling_test$(EXE)

clean:
	$(REMOVE) sampling_test$(EXE)

.PHONY: all check clean
