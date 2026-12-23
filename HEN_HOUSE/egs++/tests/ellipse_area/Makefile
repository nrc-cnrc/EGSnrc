###############################################################################
#
#  EGSnrc egs++ makefile for the ellipse area test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built):
#      make            build ellipse_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

SHAPE = ..$(DSEP)..$(DSEP)shapes$(DSEP)egs_ellipse

all: ellipse_test$(EXE)

ellipse_test$(EXE): ellipse_test.cpp $(SHAPE)$(DSEP)egs_ellipse.cpp $(SHAPE)$(DSEP)egs_ellipse.h $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) -DBUILD_ELLIPSE_DLL ellipse_test.cpp $(SHAPE)$(DSEP)egs_ellipse.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: ellipse_test$(EXE)
	.$(DSEP)ellipse_test$(EXE)

clean:
	$(REMOVE) ellipse_test$(EXE)

.PHONY: all check clean
