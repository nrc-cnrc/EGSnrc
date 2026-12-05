###############################################################################
#
#  EGSnrc XDG entry file for the fish shell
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
#  Installed as $XDG_CONFIG_HOME/EGSnrc/EGSnrc.fish (default ~/.config/EGSnrc/).
#  Sets EGS_HOME, EGS_CONFIG and HEN_HOUSE from the active EGSnrc profile and
#  sources egsnrc_fishrc_additions. Add this line to ~/.config/fish/config.fish:
#
#    test -f ~/.config/EGSnrc/EGSnrc.fish; and source ~/.config/EGSnrc/EGSnrc.fish
#
###############################################################################

function _egsnrc_entry
    set -l cfg $HOME/.config/EGSnrc
    if set -q EGSNRC_CONFIG_HOME; and test -n "$EGSNRC_CONFIG_HOME"
        set cfg $EGSNRC_CONFIG_HOME
    else if set -q XDG_CONFIG_HOME; and test -n "$XDG_CONFIG_HOME"
        set cfg $XDG_CONFIG_HOME/EGSnrc
    end

    if not test -d $cfg/profiles
        echo "No EGSnrc configuration found in $cfg" >&2
        echo "Run HEN_HOUSE/scripts/configure or HEN_HOUSE/scripts/egsnrc_migrate_config." >&2
        return 1
    end

    set -l profile default
    if test -f $cfg/active_profile
        set profile (head -n 1 $cfg/active_profile | string trim)
    end
    set -l dir $cfg/profiles/$profile
    if not test -d $dir
        echo "EGSnrc profile '$profile' not found under $cfg/profiles/" >&2
        return 1
    end

    # active machine config: active_conf, else the first *.conf (not egspp_*)
    set -l conf ""
    if test -f $dir/active_conf
        set conf (head -n 1 $dir/active_conf | string trim)
    end
    if test -z "$conf"
        set conf (ls $dir/specs 2>/dev/null | sed -n 's/\.conf$//p' | grep -v '^egspp_' | head -n 1)
    end
    if test -z "$conf"; or not test -f $dir/specs/$conf.conf
        echo "No machine configuration found for EGSnrc profile '$profile'." >&2
        return 1
    end

    set -l hh ""
    if test -f $dir/hen_house
        set hh (head -n 1 $dir/hen_house | string trim)
    else
        set hh (sed -n 's/^HEN_HOUSE = //p' $dir/specs/$conf.conf | head -n 1 | string trim)
    end
    if test -z "$hh"; or not test -f $hh/scripts/egsnrc_fishrc_additions
        echo "Could not locate HEN_HOUSE for EGSnrc profile '$profile'." >&2
        return 1
    end

    # the env file holds KEY=value lines (older files: export KEY="value")
    if test -f $dir/env
        set -l home (sed -n 's/^export //; s/^EGS_HOME=//p' $dir/env | head -n 1 | string trim -c '"')
        if test -n "$home"
            set -gx EGS_HOME $home
        end
    end

    set -gx EGS_CONFIG $dir/specs/$conf.conf

    set -g _egsnrc_additions $hh/scripts/egsnrc_fishrc_additions
end

# sourced at the top level: the additions file sets variables without -g
if _egsnrc_entry
    source $_egsnrc_additions
end
set -e _egsnrc_additions
functions -e _egsnrc_entry
