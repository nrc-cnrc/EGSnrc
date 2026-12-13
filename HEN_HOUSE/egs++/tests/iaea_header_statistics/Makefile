###############################################################################
#
#  EGSnrc makefile for the IAEA phase space header statistics test
#
#  Usage (EGS_CONFIG and HEN_HOUSE set, iaea_phsp built):
#      make            build header_statistics_test
#      make check      run it
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

INCL = -I$(HEN_HOUSE)lib$(DSEP)$(my_machine) -I$(HEN_HOUSE)iaea_phsp

all: header_statistics_test$(EXE)

header_statistics_test$(EXE): header_statistics_test.cpp $(ABS_DSO)$(libpre)iaea_phsp$(libext)
	$(CXX) $(INCL) $(DEF1) $(opt) $(lib_link1) header_statistics_test.cpp $(EOUT)$@ \
	    $(link2_prefix)iaea_phsp$(link2_suffix)

# libiaea_phsp is built with a relative install name on macOS, so point the loader at
# the dso directory. On Windows the dso directory must be in PATH, as it is for any
# egs++ application. This target has only been run on macOS.
check: header_statistics_test$(EXE)
ifeq ($(OS),Windows_NT)
	.$(DSEP)header_statistics_test$(EXE) .
else
	DYLD_LIBRARY_PATH=$(ABS_DSO) LD_LIBRARY_PATH=$(ABS_DSO) ./header_statistics_test$(EXE) .
endif

clean:
	$(REMOVE) header_statistics_test$(EXE)

.PHONY: all check clean
