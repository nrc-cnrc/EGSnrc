###############################################################################
#
#  EGSnrc egs++ makefile for the isotropic source medium selection test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, egs++ libraries built, including the
#  egs_planes geometry and egs_box_shape shape libraries):
#      make            build media_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)egs++ -I$(HEN_HOUSE)lib$(DSEP)$(my_machine)

SOURCE = ..$(DSEP)..$(DSEP)sources$(DSEP)egs_isotropic_source

all: media_test$(EXE)

media_test$(EXE): media_test.cpp $(SOURCE)$(DSEP)egs_isotropic_source.cpp $(SOURCE)$(DSEP)egs_isotropic_source.h $(ABS_DSO)$(libpre)egspp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) -DBUILD_ISOTROPIC_SOURCE_DLL media_test.cpp $(SOURCE)$(DSEP)egs_isotropic_source.cpp $(EOUT)$@ $(link2_prefix)egspp$(link2_suffix)

check: media_test$(EXE)
	.$(DSEP)media_test$(EXE)

clean:
	$(REMOVE) media_test$(EXE)

.PHONY: all check clean
