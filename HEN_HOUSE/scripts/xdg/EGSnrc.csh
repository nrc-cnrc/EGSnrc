###############################################################################
#
#  EGSnrc XDG entry file for C shells (csh, tcsh)
#  Copyright (C) 2026 National Research Council Canada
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
#  Author:          Marc Chamberland, 2026
#
#  Contributors:
#
###############################################################################
#
#  Installed as $XDG_CONFIG_HOME/EGSnrc/EGSnrc.csh (default ~/.config/EGSnrc/).
#  Sets EGS_HOME, EGS_CONFIG and HEN_HOUSE from the active EGSnrc profile and
#  sources egsnrc_cshrc_additions. Add this single line to your ~/.cshrc:
#
#    if ( -f ~/.config/EGSnrc/EGSnrc.csh ) source ~/.config/EGSnrc/EGSnrc.csh
#
###############################################################################

# The work is done inside one foreach pass so that 'break' can leave early
# without ending the shell that sources this file.
foreach _egsnrc_once (1)

    if ( $?EGSNRC_CONFIG_HOME ) then
        set _egsnrc_cfg = "$EGSNRC_CONFIG_HOME"
    else if ( $?XDG_CONFIG_HOME ) then
        set _egsnrc_cfg = "$XDG_CONFIG_HOME/EGSnrc"
    else
        set _egsnrc_cfg = "$HOME/.config/EGSnrc"
    endif

    if ( ! -d "$_egsnrc_cfg/profiles" ) then
        echo "No EGSnrc configuration found in $_egsnrc_cfg"
        echo "Run HEN_HOUSE/scripts/configure or HEN_HOUSE/scripts/egsnrc_migrate_config."
        break
    endif

    set _egsnrc_profile = "default"
    if ( -f "$_egsnrc_cfg/active_profile" ) then
        set _egsnrc_profile = "`head -n 1 $_egsnrc_cfg:q/active_profile`"
    endif
    set _egsnrc_dir = "$_egsnrc_cfg/profiles/$_egsnrc_profile"
    if ( ! -d "$_egsnrc_dir" ) then
        echo "EGSnrc profile '$_egsnrc_profile' not found under $_egsnrc_cfg/profiles/"
        break
    endif

    # active machine config: active_conf, else the first *.conf (not egspp_*)
    set _egsnrc_conf = ""
    if ( -f "$_egsnrc_dir/active_conf" ) then
        set _egsnrc_conf = "`head -n 1 $_egsnrc_dir:q/active_conf`"
    endif
    if ( "$_egsnrc_conf" == "" ) then
        set _egsnrc_conf = "`ls $_egsnrc_dir:q/specs | sed -n 's/\.conf"\$"//p' | grep -v '^egspp_' | head -n 1`"
    endif
    if ( "$_egsnrc_conf" == "" || ! -f "$_egsnrc_dir/specs/$_egsnrc_conf.conf" ) then
        echo "No machine configuration found for EGSnrc profile '$_egsnrc_profile'."
        break
    endif

    set _egsnrc_hh = ""
    if ( -f "$_egsnrc_dir/hen_house" ) then
        set _egsnrc_hh = "`head -n 1 $_egsnrc_dir:q/hen_house`"
    else
        set _egsnrc_hh = "`sed -n 's/^HEN_HOUSE = //p' $_egsnrc_dir:q/specs/$_egsnrc_conf:q.conf | head -n 1`"
    endif
    if ( "$_egsnrc_hh" == "" || ! -f "$_egsnrc_hh/scripts/egsnrc_cshrc_additions" ) then
        echo "Could not locate HEN_HOUSE for EGSnrc profile '$_egsnrc_profile'."
        break
    endif

    # the env file holds KEY=value lines (older files: export KEY="value")
    if ( -f "$_egsnrc_dir/env" ) then
        set _egsnrc_home = "`sed -n 's/^export //; s/^EGS_HOME=//p' $_egsnrc_dir:q/env | head -n 1 | tr -d '"\""'`"
        if ( "$_egsnrc_home" != "" ) setenv EGS_HOME "$_egsnrc_home"
        unset _egsnrc_home
    endif

    setenv EGS_CONFIG "$_egsnrc_dir/specs/$_egsnrc_conf.conf"

    source "$_egsnrc_hh/scripts/egsnrc_cshrc_additions"

end

unset _egsnrc_once _egsnrc_cfg _egsnrc_profile _egsnrc_dir _egsnrc_conf _egsnrc_hh
