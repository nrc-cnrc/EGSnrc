###############################################################################
#
#  EGSnrc XDG entry file for Bourne-type shells (sh, bash, zsh, ksh)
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
#  Installed as $XDG_CONFIG_HOME/EGSnrc/EGSnrc.bash (default ~/.config/EGSnrc/).
#  Sets EGS_HOME, EGS_CONFIG and HEN_HOUSE from the active EGSnrc profile and
#  sources egsnrc_bashrc_additions. Add this single line to your shell startup file:
#
#    [ -f ~/.config/EGSnrc/EGSnrc.bash ] && . ~/.config/EGSnrc/EGSnrc.bash
#
###############################################################################

_egsnrc_entry() {
    _egsnrc_cfg="${EGSNRC_CONFIG_HOME:-${XDG_CONFIG_HOME:-$HOME/.config}/EGSnrc}"
    if ! test -d "$_egsnrc_cfg/profiles"; then
        echo "No EGSnrc configuration found in $_egsnrc_cfg" >&2
        echo "Run HEN_HOUSE/scripts/configure or HEN_HOUSE/scripts/egsnrc_migrate_config." >&2
        return 1
    fi

    _egsnrc_profile="default"
    if test -f "$_egsnrc_cfg/active_profile"; then
        _egsnrc_profile=$(head -n 1 "$_egsnrc_cfg/active_profile" | tr -d '\r\n')
    fi
    _egsnrc_dir="$_egsnrc_cfg/profiles/$_egsnrc_profile"
    if ! test -d "$_egsnrc_dir"; then
        echo "EGSnrc profile '$_egsnrc_profile' not found under $_egsnrc_cfg/profiles/" >&2
        echo "Try: egsnrc list" >&2
        return 1
    fi

    # active machine config: active_conf, else the first *.conf (not egspp_*)
    _egsnrc_conf=""
    if test -f "$_egsnrc_dir/active_conf"; then
        _egsnrc_conf=$(head -n 1 "$_egsnrc_dir/active_conf" | tr -d '\r\n')
    fi
    if test -z "$_egsnrc_conf"; then
        _egsnrc_conf=$(ls "$_egsnrc_dir/specs" 2>/dev/null | sed -n 's/\.conf$//p' | \
                       grep -v '^egspp_' | head -n 1)
    fi
    if test -z "$_egsnrc_conf" || ! test -f "$_egsnrc_dir/specs/$_egsnrc_conf.conf"; then
        echo "No machine configuration found for EGSnrc profile '$_egsnrc_profile'" >&2
        echo "(expected $_egsnrc_dir/specs/${_egsnrc_conf:-<name>}.conf)." >&2
        return 1
    fi

    _egsnrc_hh=""
    if test -f "$_egsnrc_dir/hen_house"; then
        _egsnrc_hh=$(head -n 1 "$_egsnrc_dir/hen_house" | tr -d '\r\n')
    else
        _egsnrc_hh=$(sed -n 's/^HEN_HOUSE = //p' "$_egsnrc_dir/specs/$_egsnrc_conf.conf" | \
                     head -n 1 | tr -d '\r\n')
    fi
    if test -z "$_egsnrc_hh" || ! test -f "$_egsnrc_hh/scripts/egsnrc_bashrc_additions"; then
        echo "Could not locate HEN_HOUSE for EGSnrc profile '$_egsnrc_profile'" >&2
        echo "(${_egsnrc_hh:-not set} in $_egsnrc_dir/hen_house)." >&2
        return 1
    fi

    # the env file holds KEY=value lines (older files: export KEY="value")
    if test -f "$_egsnrc_dir/env"; then
        _egsnrc_home=$(sed -n 's/^[[:space:]]*\(export[[:space:]][[:space:]]*\)\{0,1\}EGS_HOME=//p' \
                       "$_egsnrc_dir/env" | head -n 1 | sed 's/^"\(.*\)"$/\1/' | tr -d '\r\n')
        if test -n "$_egsnrc_home"; then
            EGS_HOME="$_egsnrc_home"
            export EGS_HOME
        fi
    fi

    EGS_CONFIG="$_egsnrc_dir/specs/$_egsnrc_conf.conf"
    export EGS_CONFIG

    . "$_egsnrc_hh/scripts/egsnrc_bashrc_additions"
}

if _egsnrc_entry; then
    unset _egsnrc_cfg _egsnrc_profile _egsnrc_dir _egsnrc_conf _egsnrc_hh _egsnrc_home
    unset -f _egsnrc_entry
else
    unset _egsnrc_cfg _egsnrc_profile _egsnrc_dir _egsnrc_conf _egsnrc_hh _egsnrc_home
    unset -f _egsnrc_entry
    return 1 2>/dev/null || exit 1
fi
