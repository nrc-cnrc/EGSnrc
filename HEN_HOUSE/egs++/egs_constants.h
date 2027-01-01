/*
###############################################################################
#
#  EGSnrc physical constants
#  Copyright (C) 2027 National Research Council Canada
#
#  This file is part of EGSnrc.
#
#  EGSnrc is free software: you can redistribute it and/or modify it under
#  the terms of the GNU Affero General Public License as published by the
#  Free Software Foundation, either version 3 of the License, or (at your
#  option) any later version.
#
#  EGSnrc is distributed in the hope that it will be useful, but WITHOUT ANY
#  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
#  FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for
#  more details.
#
#  You should have received a copy of the GNU Affero General Public License
#  along with EGSnrc. If not, see <http://www.gnu.org/licenses/>.
#
###############################################################################
#
#  Author:          Marc Chamberland, 2027
#
#  Contributors:
#
###############################################################################
*/


/*! \file egs_constants.h
 *  \brief The physical constants shared by the Mortran and C++ codes of EGSnrc
 *
 *  Change a value here to change it in the transport and in the user codes.
 *  PEGS4 is the exception: pegs4.mortran and pegs4_macros.mortran have their
 *  own, older values, because changing them changes the cross sections.
 *
 *  This file is for C++ and fixed-form Fortran only, not for C. C++ code includes
 *  this file and uses the names below. Mortran code uses COMIN/CONSTANTS/ of
 *  egsnrc.macros, which gives it the same values as Fortran parameters, or PRM
 *  of COMIN/USEFUL/ for the electron rest energy.
 *
 *  Values are from CODATA 2022, https://physics.nist.gov/cuu/Constants
 *
 *  Rules for this file, because the preprocessor of the Fortran compiler reads
 *  it too:
 *    - only preprocessor lines and comments like this one, no C++ code and no
 *      double slash comments;
 *    - write a value as EGS_CONSTANT(digits, sign, exponent), which gives
 *      a double precision number in both languages. In Fortran it becomes
 *      e.g. 1.602176634 D - 19, where the blanks have no meaning because the
 *      source is in fixed form.
 */

#ifndef EGS_CONSTANTS_
#define EGS_CONSTANTS_

#ifdef __cplusplus
#define EGS_CONSTANT_JOIN(digits,sign,exponent) digits##e##sign##exponent
#define EGS_CONSTANT(digits,sign,exponent) EGS_CONSTANT_JOIN(digits,sign,exponent)
#else
#define EGS_CONSTANT(digits,sign,exponent) digits D sign exponent
#endif

/* Digits of the elementary charge, used more than once below (exact) */
#define EGS_E_DIGITS 1.602176634

/*! Electron rest energy in MeV */
#define EGS_ELECTRON_REST_ENERGY EGS_CONSTANT(0.51099895069,+,0)

/*! Electron mass in kg */
#define EGS_ELECTRON_MASS_KG EGS_CONSTANT(9.1093837139,-,31)

/*! Elementary charge in C, also the number of J in one eV (exact) */
#define EGS_ELEMENTARY_CHARGE EGS_CONSTANT(EGS_E_DIGITS,-,19)

/*! Converts MeV/g to Gy (exact) */
#define EGS_MEV_PER_G_TO_GY EGS_CONSTANT(EGS_E_DIGITS,-,10)

/*! Speed of light in vacuum in m/s (exact) */
#define EGS_SPEED_OF_LIGHT EGS_CONSTANT(299792458.0,+,0)

/*! Inverse of the fine-structure constant */
#define EGS_INV_FINE_STRUCTURE EGS_CONSTANT(137.035999177,+,0)

/*! Reduced Compton wavelength of the electron in m */
#define EGS_REDUCED_COMPTON_WAVELENGTH EGS_CONSTANT(3.8615926744,-,13)

/*! Atomic mass constant in units of 1e-24 g. With this, rho/(u*A) is the number
    of atoms per cm and barn */
#define EGS_ATOMIC_MASS_UNIT EGS_CONSTANT(1.66053906892,+,0)

#endif
