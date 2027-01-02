/*
###############################################################################
#
#  EGSnrc egs++ spectra
#  Copyright (C) 2015 National Research Council Canada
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
#  Author:          Iwan Kawrakow, 2005
#
#  Contributors:    Frederic Tessier
#                   Reid Townson
#                   Ernesto Mainegra-Hing
#                   Marie-Luise Kuhlmann
#
###############################################################################
*/


/*! \file egs_spectra.cpp
 *  \brief EGS_BaseSpectrum implementation and several concrete spectra
 *  \IK
 */

#include "egs_base_source.h"
#include "egs_rndm.h"
#include "egs_alias_table.h"
#include "egs_input.h"
#include "egs_math.h"
#include "egs_spectra.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include "egs_math.h"
#include <fstream>
#ifndef NO_SSTREAM
    #include <sstream>
    #define S_STREAM std::istringstream
#else
    #include <strstream>
    #define S_STREAM std::istrstream
#endif
#include <limits>


using namespace std;



/*! \brief A monoenergetic particle spectrum.
  \ingroup egspp_main


  A monoenergetic spectrum is defined in the input file via
  \verbatim
  :start spectrum:
      type = monoenergetic
      energy = the kinetic energy of the particles
   :stop spectrum:
   \endverbatim
 */
class EGS_EXPORT EGS_MonoEnergy : public EGS_BaseSpectrum {

public:

    /*! \brief Construct a monoenergetic spectrum with energy \a energy. */
    EGS_MonoEnergy(EGS_Float energy) : EGS_BaseSpectrum(), E(energy) {
        char buf[1024];
        sprintf(buf,"monoenergetic %g MeV",E);
        type = buf;
    };
    ~EGS_MonoEnergy() {};
    EGS_Float expectedAverage() const {
        return E;
    };
    EGS_Float maxEnergy() const {
        return E;
    };

protected:

    EGS_Float sample(EGS_RandomGenerator *) {
        return E;
    };

    EGS_Float E; //!< The spectrum energy.

};

static inline EGS_Float getGaussianRN(EGS_RandomGenerator *rndm) {
    static bool have_x = false;
    static EGS_Float the_x;
    if (have_x) {
        have_x = false;
        return the_x;
    }
    EGS_Float r = sqrt(-2*log(1-rndm->getUniform()));
    EGS_Float cphi, sphi;
    rndm->getAzimuth(cphi,sphi);
    the_x = r*sphi;
    have_x = true;
    return r*cphi;
};

/*! \brief A Gaussian spectrum
 \ingroup egspp_main


 A Gaussian spectrum is defined in the input file via
\verbatim
:start spectrum:
    type = Gaussian
    mean energy = the mean kinetic energy
    sigma = the sigma of the spectrum
    or
    fwhm = the full-width-at-half-maximum of the spectrum
:stop spectrum:
\endverbatim

 */
class EGS_EXPORT EGS_GaussianSpectrum : public EGS_BaseSpectrum {

public:

    /*! \brief Construct a Gaussian spectrum with mean energy \a mean_energy
     * and width \a Sigma.
     *
     * If \a Sigma is less than zero, it is interpreted as -FWHM.
     * The mean energy \em must be greater than zero.
     */
    EGS_GaussianSpectrum(EGS_Float mean_energy, EGS_Float Sigma) :
        EGS_BaseSpectrum(), Eo(mean_energy), sigma(Sigma) {
        if (Eo <= 0) egsFatal("EGS_GaussianSpectrum: attempt to construct "
                                  "a spectrum with a negative mean energy (%g)\n",Eo);
        if (sigma < 0) {
            sigma = -sigma*0.4246609;    // i.e. assume
        }
        // the user has specified FWHM
        char buf[1024];
        sprintf(buf,"Gaussian spectrum with Eo = %g and sigma = %g",Eo,sigma);
        type = buf;
        if (Eo - 5*sigma > 0) {
            Emax = Eo + 5*sigma;
        }
        else {
            Emax = 2*Eo;
        }
    };
    ~EGS_GaussianSpectrum() {};
    EGS_Float expectedAverage() const {
        return Eo;
    };
    EGS_Float maxEnergy() const {
        return Emax;
    };

    EGS_Float sample(EGS_RandomGenerator *rndm) {
        EGS_Float E;
        do {
            E = Eo + sigma*getGaussianRN(rndm);
        }
        while (E <= 0 || E > Emax);
        return E;
    };

protected:

    EGS_Float  Eo;    //!< The mean energy
    EGS_Float  sigma; //!< The Gaussian width
    /*! \brief The maximum energy
     *
     * If \f$E_0\f$ is too close to zero (less than 5 standard deviations)
     * The Gaussian spectrum is truncated to \f$E_{\rm max}\f$ so that it
     * is still symmetric around \f$E_0\f$.
     */
    EGS_Float  Emax;
};

/*! \brief A double-Gaussian spectrum
 *
 * \ingroup egspp_main
 *
 *
 * A double-Gaussian spectrum is a spectrum that consists of two Gaussian
 * distributions with the same mean energy \f$E_0\f$ but different widths
 * smoothly joined together at \f$E_0\f$ so that for \f$E < E_0\f$ the
 * probability distribution is given by the first Gaussian and for
 * \f$E > E_0\f$ by the second. This type of spectrum has been used to
 * describe the spectrum of electrons impinging on the bremsstrahlung target
 * of some medical linear accelerators. It is defined via
\verbatim
:start spectrum:
    type = Double Gaussian
    mean energy = the mean kinetic energy Eo
    sigma = the two sigmas of the spectrum
    or
    fwhm = the two fwhms of the spectrum
:stop spectrum:
\endverbatim
 */
class EGS_EXPORT EGS_DoubleGaussianSpectrum : public EGS_BaseSpectrum {

public:

    /*! \brief Construct a double-Gaussian spectrum with mean energy
     * \a mean_energy and widths \a sig_left and \a sig_right.
     */
    EGS_DoubleGaussianSpectrum(EGS_Float mean_energy, EGS_Float sig_left,
                               EGS_Float sig_right) : EGS_BaseSpectrum(), Eo(mean_energy),
        sleft(sig_left), sright(sig_right) {
        if (sleft < 0) {
            sleft = -sleft*0.4246609;
        }
        if (sright< 0) {
            sright= -sright*0.4246609;
        }
        Emax = Eo + 4*sright;
        if (Eo - 4*sleft < 0) egsWarning("EGS_DoubleGaussianSpectrum: "
                                             "for Eo=%g, sigma=%g the spectrum is cut off at zero energy\n",
                                             Eo,sleft);
        p = sleft/(sleft + sright);
        char buf[1024];
        sprintf(buf,"Double Gaussian spectrum with Eo = %g sig(left) = %g"
                " and sig(right) = %g",Eo,sleft,sright);
        type = buf;
    };
    ~EGS_DoubleGaussianSpectrum() {};
    EGS_Float maxEnergy() const {
        return Emax;
    };
    EGS_Float expectedAverage() const {
        return Eo + sqrt(2/M_PI)*(sright-sleft);
    };

protected:

    EGS_Float Eo;     //!< The mean energy
    EGS_Float Emax;   //!< The maximum energy
    EGS_Float sleft;  //!< The width of the spectrum left of Eo
    EGS_Float sright; //!< The width of the spectrum right of Eo
    EGS_Float p;      /*!< The probability for picking energies from the left
                           or right Gaussian */

    EGS_Float sample(EGS_RandomGenerator *rndm) {
        EGS_Float E;
        if (rndm->getUniform() < p) {
            do {
                E = Eo-sleft*fabs(getGaussianRN(rndm));
            }
            while (E <= 0);
        }
        else {
            do {
                E = Eo+sright*fabs(getGaussianRN(rndm));
            }
            while (E > Emax);
        }
        return E;
    };

};

/*! \brief A uniform energy spectrum.
 *
 * \ingroup egspp_main
 *
 * A uniform energy spectrum is a spectrum where the probability distribution
 * is uniform between a minimum and a maximum energy and zero outside of
 * the energy interval. This type of spectrum is defined via
\verbatim
:start spectrum:
    type = uniform
    range = minimum and maximum energy
    or
    minimum energy = Emin
    maximum energy = Emax
:stop spectrum:
\endverbatim

 */
class EGS_EXPORT EGS_UniformSpectrum : public EGS_BaseSpectrum {

public:

    /*! \brief Construct a uniform spectrum between \a emin and \a emax. */
    EGS_UniformSpectrum(EGS_Float emin, EGS_Float emax) : EGS_BaseSpectrum(),
        Emin(emin), Emax(emax), de(emax - emin) {
        char buf[1024];
        sprintf(buf,"Uniform spectrum with Emin = %g Emax = %g",Emin,Emax);
        type = buf;
    };
    ~EGS_UniformSpectrum() {};
    EGS_Float maxEnergy() const {
        return Emax;
    };
    EGS_Float expectedAverage() const {
        return (Emin+Emax)/2;
    };

protected:

    EGS_Float sample(EGS_RandomGenerator *rndm) {
        return Emin + rndm->getUniform()*de;
    };

    EGS_Float Emin;  //!< The minimum energy
    EGS_Float Emax;  //!< The maximum energy
    EGS_Float de;    //!< Emax - Emin
};


//
// The following function is used to skip potentially present
// commas as separators in spectrum files. With it we can write
//   stream >> input1 >> skipsep >> input2;
// and it will work for white space and for comma separated input.
//
istream &skipsep(istream &in) {
    char c;
    for (EGS_I64 loopCount=0; loopCount<=loopMax; ++loopCount) {
        if (loopCount == loopMax) {
            egsFatal("skipsep: Too many iterations were required! Input may be invalid, or consider increasing loopMax.");
            return in;
        }
        in.get(c);
        if (in.eof() || in.fail() || !in.good()) {
            break;
        }
        if (c == ',') {
            break;
        }
        if (!isspace(c)) {
            in.putback(c);
            break;
        }
    }
    return in;
}

static char spec_msg1[] = "EGS_BaseSpectrum::createSpectrum:";

//
// Skip a comment after the numbers of a line of a spectrum file. Numbers and
// commas are not skipped. Text that directly follows a number is an error, unless
// it starts with # or !: it can be a part of the number, e.g. 1.0D-3.
//
static istream &skipComment(istream &in) {
    if (in.fail() || in.eof()) {
        return in;
    }
    int c = in.peek();
    bool space = false;
    while (c == ' ' || c == '\t' || c == '\r') {
        in.get();
        c = in.peek();
        space = true;
    }
    if (c == EOF) {
        in.clear(ios::eofbit);      // not an error
    }
    else if (c == '#' || c == '!' ||
             (space && c != '\n' && !isdigit(c) && !strchr("+-.,",c))) {
        string comment;
        getline(in,comment);
    }
    else if (!space && c != '\n' && c != ',') {
        in.setstate(ios::failbit);
    }
    return in;
}

//
// Read a spectrum file. Returns false after a warning if there is an error.
// The first of the energies of a histogram is the lower edge of the first bin.
//
static bool readSpectrumFile(const string &file, int &mode,
                             vector<EGS_Float> &eners, vector<EGS_Float> &probs) {
    ifstream sdata(file.c_str());
    if (!sdata) {
        egsWarning("%s failed to open spectrum file %s\n",spec_msg1,file.c_str());
        return false;
    }
    string title;
    if (!getline(sdata,title)) {
        egsWarning("%s error while reading title of spectrum file %s\n",
                   spec_msg1,file.c_str());
        return false;
    }
    EGS_Float emin;
    int nbin;
    if (!(sdata >> nbin >> skipsep >> emin >> skipsep >> mode >> skipComment)) {
        egsWarning("%s error while reading spectrum type and "
                   "number of bins in spectrum file %s\n",spec_msg1,file.c_str());
        return false;
    }
    if (mode == 0 || mode == 1) {
        eners.push_back(emin);
    }
    EGS_Float e, p;
    for (int j=0; j<nbin; j++) {
        if (!(sdata >> e >> skipsep >> p >> skipComment)) {
            egsWarning("%s error while reading energy and probability number %d of"
                       " spectrum file %s\n  The second line of the file gives"
                       " the number of them as %d\n",
                       spec_msg1,j+1,file.c_str(),nbin);
            return false;
        }
        eners.push_back(e);
        probs.push_back(p);
    }
    if (sdata >> e >> skipsep >> p) {
        egsWarning("%s only the first %d energies of spectrum file %s are used,\n"
                   "  as given in its second line, but there are more\n",
                   spec_msg1,nbin,file.c_str());
    }
    return true;
}

//
// Check the energies and probabilities and create a spectrum from them.
// Returns 0 after a warning if there is an error.
//
static EGS_BaseSpectrum *createTabulatedSpectrum(int mode,
        const vector<EGS_Float> &eners, const vector<EGS_Float> &probs,
        const string &file) {
    string where = file.empty() ? "" : " in spectrum file " + file;
    if (mode < 0 || mode > 3) {
        egsWarning("%s unknown spectrum mode %d%s\n",spec_msg1,mode,where.c_str());
        return 0;
    }
    // the types of EGS_AliasTable
    int itype = mode == 2 ? 0 : mode == 3 ? 2 : 1;
    int n = eners.size(), np = probs.size();
    if (itype == 1 && np != n-1) {
        egsWarning("%s for spectrum modes 0 and 1 the number of energies"
                   " must be the number of probabilities + 1\n",spec_msg1);
        return 0;
    }
    if (itype != 1 && np != n) {
        egsWarning("%s for spectrum modes 2 and 3 the number of "
                   "energies must be equal to the number of probabilities\n",spec_msg1);
        return 0;
    }
    if (n < (itype ? 2 : 1)) {
        egsWarning("%s a spectrum of mode %d needs at least %d energies, but there"
                   " are %d%s\n",spec_msg1,mode,itype ? 2 : 1,n,where.c_str());
        return 0;
    }
    for (int j=0; j<n; j++) {
        if (!(eners[j] >= 0) || eners[j] > numeric_limits<EGS_Float>::max()) {
            egsWarning("%s energies must not be negative, but energy %d is %g%s\n",
                       spec_msg1,j+1,eners[j],where.c_str());
            return 0;
        }
        if (itype && j && eners[j] <= eners[j-1]) {
            egsWarning("%s energies must be in increasing order.\n  This is not the"
                       " case for energies %d and %d (%g, %g)%s\n",
                       spec_msg1,j,j+1,eners[j-1],eners[j],where.c_str());
            return 0;
        }
    }
    vector<EGS_Float> f(probs);
    EGS_Float sum = 0;
    for (int j=0; j<np; j++) {
        if (!(f[j] >= 0) || f[j] > numeric_limits<EGS_Float>::max()) {
            egsWarning("%s probabilities must not be negative, but probability %d is"
                       " %g%s\n",spec_msg1,j+1,f[j],where.c_str());
            return 0;
        }
        sum += f[j];
        if (mode == 0) {
            f[j] /= (eners[j+1]-eners[j]);
        }
    }
    if (!(sum > 0)) {
        egsWarning("%s all probabilities are zero%s\n",spec_msg1,where.c_str());
        return 0;
    }
    return new EGS_TabulatedSpectrum(n,&eners[0],&f[0],itype,
                                     file.empty() ? 0 : file.c_str());
}

EGS_BaseSpectrum *EGS_BaseSpectrum::createSpectrum(EGS_Input *input) {
    if (!input) {
        egsWarning("%s got null input?\n",spec_msg1);
        return 0;
    }
    EGS_Input *inp = input;
    bool delete_it = false;
    if (!input->isA("spectrum")) {
        inp = input->takeInputItem("spectrum");
        if (!inp) {
            egsWarning("%s no 'spectrum' input!\n",spec_msg1);
            return 0;
        }
        delete_it = true;
    }
    string stype;
    int err = inp->getInput("type",stype);
    if (err) {
        egsWarning("%s wrong/missing 'type' input\n",spec_msg1);
        if (delete_it) {
            delete inp;
        }
        return 0;
    }
    EGS_BaseSpectrum *spec = 0;
    if (inp->compare(stype,"monoenergetic")) {
        EGS_Float Eo;
        err = inp->getInput("energy",Eo);
        if (err) egsWarning("%s wrong/missing 'energy' input for a "
                                "monoenergetic spectrum\n",spec_msg1);
        else if (!(Eo >= 0)) egsWarning("%s the energy must not be negative but"
                                            " your input was %g\n",spec_msg1,Eo);
        else {
            spec = new EGS_MonoEnergy(Eo);
        }
    }
    else if (inp->compare(stype,"Gaussian")) {
        EGS_Float Eo, sig, fwhm;
        int err1 = inp->getInput("mean energy",Eo);
        int err2 = inp->getInput("sigma",sig);
        int err3 = inp->getInput("fwhm",fwhm);
        if (err1 || (err2 && err3)) {
            if (err1) egsWarning("%s wrong/missing 'mean energy' input"
                                     " for a Gaussian spectrum\n",spec_msg1);
            else egsWarning("%s wrong/missing 'sigma' and 'FWHM' input for a "
                                "Gaussian spectrum\n",spec_msg1);

        }
        else {
            if (Eo <= 0) egsWarning("%s mean energy must be positive but your"
                                        " input was %g\n",spec_msg1,Eo);
            else {
                if (!err2) {
                    if (sig <= 0) egsWarning("%s sigma must be positive"
                                                 " but your input was %g\n",spec_msg1,sig);
                    else {
                        spec = new EGS_GaussianSpectrum(Eo,sig);
                    }
                }
                else {
                    if (fwhm <= 0)  egsWarning("%s FWHM must be positive"
                                                   " but your input was %g\n",spec_msg1,fwhm);
                    else {
                        spec = new EGS_GaussianSpectrum(Eo,-fwhm);
                    }
                }
            }
        }
    }
    else if (inp->compare(stype,"Double Gaussian")) {
        EGS_Float Eo;
        vector<EGS_Float> sig, fwhm;
        int err1 = inp->getInput("mean energy",Eo);
        int err2 = inp->getInput("sigma",sig);
        int err3 = inp->getInput("fwhm",fwhm);
        if (!err1 && Eo <= 0) {
            err1 = 1;
        }
        if (!err2 && sig.size() != 2) {
            err2 = 1;
        }
        if (!err2 && (sig[0] <= 0 || sig[1] <= 0)) {
            err2 = 1;
        }
        if (!err3 && fwhm.size() != 2) {
            err3 = 1;
        }
        if (!err3 && (fwhm[0] <= 0 || fwhm[1] <= 0)) {
            err3 = 1;
        }
        if (err1 || (err2 && err3)) {
            if (err1) egsWarning("%s wrong/missing 'mean energy' input"
                                     " for a Double Gaussian spectrum\n",spec_msg1);
            if (err2 && err3) egsWarning("%s wrong/missing 'sigma' and 'FWHM'"
                                             " input for a Double Gaussian spectrum\n",spec_msg1);
        }
        else {
            if (!err2 && !err3) egsWarning("%s found 'sigma' and 'FWHM' "
                                               "input, using 'sigma'\n",spec_msg1);
            if (!err2) {
                spec = new EGS_DoubleGaussianSpectrum(Eo,sig[0],sig[1]);
            }
            else {
                spec = new EGS_DoubleGaussianSpectrum(Eo,-fwhm[0],-fwhm[1]);
            }
        }
    }
    else if (inp->compare(stype,"uniform")) {
        vector<EGS_Float> range;
        EGS_Float Emin, Emax;
        int err1 = inp->getInput("range",range);
        int err2 = inp->getInput("minimum energy",Emin);
        int err3 = inp->getInput("maximum energy",Emax);
        bool reversed = !err2 && !err3 && Emin > Emax;
        if (reversed) {
            egsWarning("%s Emin (%g) is greater than Emax (%g)?\n",
                       spec_msg1,Emin,Emax);
            err2 = 1;
            err3 = 1;
        }
        if (!err1 && range.size() != 2) {
            egsWarning("%s 'range' needs 2 energies, but the input has %d\n",
                       spec_msg1,(int)range.size());
            err1 = 1;
        }
        // use 'minimum energy' and 'maximum energy' if both are given
        if (err2 || err3) {
            if (!err1) {
                Emin = range[0] < range[1] ? range[0] : range[1];
                Emax = range[0] < range[1] ? range[1] : range[0];
            }
        }
        else {
            err1 = 0;
        }
        if (err1) {
            if (!reversed) egsWarning("%s wrong/missing 'range' and"
                                          " 'minimum/maximum energy' input\n",spec_msg1);
        }
        else if (!(Emin >= 0)) egsWarning("%s the minimum energy must not be"
                                              " negative but your input was %g\n",spec_msg1,Emin);
        else {
            spec = new EGS_UniformSpectrum(Emin,Emax);
        }
    }
    else if (inp->compare(stype,"tabulated spectrum")) {
        string spec_file;
        vector<EGS_Float> eners, probs;
        int mode;
        bool is_ok;
        err = inp->getInput("spectrum file",spec_file);
        if (!err) {
            // Expands FIRST environment variable found in spec_file
            spec_file = egsExpandPath(spec_file);
            is_ok = readSpectrumFile(spec_file,mode,eners,probs);
        }
        else {
            int err1 = inp->getInput("energies",eners);
            int err2 = inp->getInput("probabilities",probs);
            int err3 = inp->getInput("spectrum mode",mode);      // according to EGSnrc convention
            if (err3) {
                err3 = inp->getInput("spectrum type",mode);      // deprecated
            }
            if (err1) egsWarning("%s wrong/missing 'energies' input\n",
                                     spec_msg1);
            if (err2) egsWarning("%s wrong/missing 'probabilities' "
                                     "input\n",spec_msg1);
            if (err3) egsWarning("%s wrong/missing 'spectrum mode' input\n",
                                     spec_msg1);
            is_ok = !err1 && !err2 && !err3;
        }
        if (is_ok) {
            spec = createTabulatedSpectrum(mode,eners,probs,spec_file);
        }
    }
    else {
        egsWarning("%s unknown spectrum type %s\n",spec_msg1,stype.c_str());
    }
    if (delete_it) {
        delete inp;
    }
    return spec;
}
