#!/bin/sh
###############################################################################
#
#  EGSnrc tests for the XDG profile configuration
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
#  Exercises egsnrc_config_paths, the egsnrc command, the shell entry files
#  (EGSnrc.bash in sh, bash and zsh; EGSnrc.csh) and egsnrc_migrate_config in a
#  temporary directory, with fake install trees. Nothing is built.
#
#  Usage: sh HEN_HOUSE/scripts/tests/test_xdg_config.sh
#
###############################################################################

_my_dir=$(cd "$(dirname "$0")" && pwd)
_scripts=$(dirname "$_my_dir")
. "$_scripts/egsnrc_config_paths"

_fail=0
_ok() { echo "OK:   $*"; }
_bad() { echo "FAIL: $*"; _fail=1; }
# _check <description> <command ...>: the command must succeed
_check() {
    _what="$1"
    shift
    if "$@" >/dev/null 2>&1; then _ok "$_what"; else _bad "$_what"; fi
}
# _is <description> <actual> <expected>
_is() {
    if test "$2" = "$3"; then _ok "$1"; else _bad "$1 (got '$2', expected '$3')"; fi
}

_tmp=$(cd "$(mktemp -d)" && pwd -P)
trap 'rm -rf "$_tmp"' EXIT
trap 'exit 1' INT TERM

# an isolated environment: nothing is read from or written to the real HOME
unset EGSNRC_CONFIG_HOME EGS_HOME EGS_CONFIG HEN_HOUSE EGSNRC_PROFILE
unset EGSNRC_PATH_ADDED EGSNRC_DYLD_ADDED EGSNRC_SHELL_WRAPPER
HOME="$_tmp/home"
XDG_CONFIG_HOME="$_tmp/home/.config"
SHELL=/bin/sh
export HOME XDG_CONFIG_HOME SHELL
mkdir -p "$HOME"
_cfg=$(egsnrc_config_home)

# _make_install <dir>: a minimal fake install tree, returns its HEN_HOUSE
_make_install() {
    _hh="$1/HEN_HOUSE"
    mkdir -p "$_hh/scripts/xdg" "$_hh/specs" "$_hh/user_codes/egs_app" "$1/egs_home/egs_app"
    for _f in egsnrc egsnrc_config_paths egsnrc_migrate_config \
              egsnrc_bashrc_additions egsnrc_cshrc_additions; do
        cp "$_scripts/$_f" "$_hh/scripts/"
    done
    chmod +x "$_hh/scripts/egsnrc" "$_hh/scripts/egsnrc_migrate_config"
    cp "$_scripts"/xdg/EGSnrc.* "$_hh/scripts/xdg/"
    touch "$_hh/specs/unix.spec"
    printf 'new makefile\n' > "$_hh/user_codes/egs_app/Makefile"
    printf 'source\n' > "$_hh/user_codes/egs_app/egs_app.cpp"
    printf 'old makefile\n' > "$1/egs_home/egs_app/Makefile"
    printf '%s/\n' "$_hh"
}
# _make_conf <file> <machine> <HEN_HOUSE>
_make_conf() {
    printf 'my_machine = %s\nHEN_HOUSE = %s\nUSER_SPEC_DIR = %s/\n' \
        "$2" "$3" "$(dirname "$1")" > "$1"
}

_hh1=$(_make_install "$_tmp/egs-one")
_hh2=$(_make_install "$_tmp/egs2")
_egsnrc="${_hh1}scripts/egsnrc"

echo "--- profile layout"
_is 'default profile name' "$(egsnrc_default_profile_name "$_hh1")" 'egs-one'
_is 'sanitized name' "$(egsnrc_sanitize_name 'My Prof/../x.1')" 'my-profx1'

egsnrc_ensure_profile_layout one "$_hh1"
_specs1=$(egsnrc_user_specs_dir one)
_make_conf "$_specs1/gnu.conf" gnu "$_hh1"
_make_conf "$_specs1/debug.conf" debug "$_hh1"
touch "$_specs1/egspp_gnu.conf" "$_specs1/egspp_debug.conf"
egsnrc_write_profile_env one gnu "$_tmp/egs-one/egs_home"
egsnrc_set_active_profile one
egsnrc_install_xdg_shell_files "$_hh1"

egsnrc_ensure_profile_layout two "$_hh2"
_specs2=$(egsnrc_user_specs_dir two)
_make_conf "$_specs2/other.conf" other "$_hh2"
egsnrc_write_profile_env two other "$_tmp/egs2/egs_home"

_check 'entry files installed' test -f "$_cfg/EGSnrc.bash" -a -f "$_cfg/EGSnrc.csh" -a -f "$_cfg/EGSnrc.fish"
_is 'env file is plain data' "$(grep -c '^EGS_HOME=' "$_cfg/profiles/one/env")" 1
_is 'EGS_HOME read back' "$(egsnrc_read_env_value one EGS_HOME)" "$_tmp/egs-one/egs_home/"
_is 'hen_house read back' "$(egsnrc_profile_hen_house_read one)" "$_hh1"
_is 'config list skips egspp files' "$(egsnrc_list_confs one | tr '\n' ' ')" 'debug gnu '
_check 'profile owned by another install' egsnrc_profile_owned_by_other one "$_hh2"
_check 'profile owned by this install' test "$(egsnrc_unique_profile_name one "$_hh1")" = one
_is 'unique name avoids a taken profile' "$(egsnrc_unique_profile_name one "$_hh2")" 'one-2'

printf 'export EGS_HOME="/old/style/"\nexport EGS_CONFIG="/x.conf"\n' > "$_cfg/profiles/two/env.old"
cp "$_cfg/profiles/two/env" "$_cfg/profiles/two/env.new"
cp "$_cfg/profiles/two/env.old" "$_cfg/profiles/two/env"
_is 'old export-style env file still read' "$(egsnrc_read_env_value two EGS_HOME)" '/old/style/'
mv "$_cfg/profiles/two/env.new" "$_cfg/profiles/two/env"
rm "$_cfg/profiles/two/env.old"

echo "--- egsnrc command"
_check 'list shows both profiles' sh -c "'$_egsnrc' list | grep -q '\* one' && '$_egsnrc' list | grep -q ' two'"
_check 'use <profile>' sh -c "'$_egsnrc' use two | grep -q 'Switched active profile'"
_is 'active_profile updated' "$(egsnrc_read_active_profile)" two
_check 'shorthand: egsnrc <profile>' "$_egsnrc" one
_is 'shorthand switched profile' "$(egsnrc_read_active_profile)" one
_check 'unknown profile refused' sh -c "! '$_egsnrc' use nosuch"
_check 'config use' "$_egsnrc" config use debug
_is 'active_conf updated' "$(egsnrc_read_active_conf one)" debug
_is 'config use keeps EGS_HOME' "$(egsnrc_read_env_value one EGS_HOME)" "$_tmp/egs-one/egs_home/"
_check 'config use rejects egspp file' sh -c "! '$_egsnrc' config use egspp_gnu"
_check 'config use rejects missing config' sh -c "! '$_egsnrc' config use nosuch"
_check '--apply without the shell function says so' \
    sh -c "'$_egsnrc' config use gnu --apply | grep -q 'This shell was not changed'"

echo "--- sync"
_check 'sync makefiles' sh -c "'$_egsnrc' sync egs_app | grep -q 'synced Makefile: egs_app'"
_is 'Makefile refreshed' "$(cat "$_tmp/egs-one/egs_home/egs_app/Makefile")" 'new makefile'
_check 'sync user-codes' "$_egsnrc" sync user-codes egs_app
_check 'user code copied in place' test -f "$_tmp/egs-one/egs_home/egs_app/egs_app.cpp"
_check 'user code not nested' test ! -e "$_tmp/egs-one/egs_home/egs_app/egs_app"
_check 'sync --profile' sh -c "'$_egsnrc' sync --profile two --dry-run | grep -q 'egs2/egs_home'"
rm "$_cfg/profiles/two/env"
_check 'sync refuses a profile without EGS_HOME' \
    sh -c "! EGS_HOME='$_tmp/egs-one/egs_home/' '$_egsnrc' sync --profile two"
egsnrc_write_profile_env two other "$_tmp/egs2/egs_home"

# _entry_test <shell>: source the entry file, then switch profile with --apply
_entry_test() {
    _sh="$1"
    if ! command -v "$_sh" >/dev/null 2>&1; then
        echo "SKIP: $_sh not installed"
        return 0
    fi
    echo "--- EGSnrc.bash in $_sh"
    _out=$("$_sh" -c '
        . "$1/EGSnrc.bash" || exit 1
        echo "hh=$HEN_HOUSE"
        echo "home=$EGS_HOME"
        echo "conf=$EGS_CONFIG"
        case ":$PATH:" in *":${HEN_HOUSE}scripts/bin:"*) echo "path=yes" ;; esac
        echo "leaked=$(set | grep -c "^_egsnrc_")"
        . "$1/EGSnrc.bash"
        echo "dups=$(echo "$PATH" | tr ":" "\n" | grep -c "^${HEN_HOUSE}scripts/bin\$")"
        old_hh=$HEN_HOUSE
        egsnrc use two --apply >/dev/null || exit 1
        echo "hh2=$HEN_HOUSE"
        echo "home2=$EGS_HOME"
        echo "conf2=$EGS_CONFIG"
        case ":$PATH:" in *":${old_hh}scripts/bin:"*) echo "stale=yes" ;; *) echo "stale=no" ;; esac
        case ":$PATH:" in *":${HEN_HOUSE}scripts/bin:"*) echo "path2=yes" ;; esac
        egsnrc use one >/dev/null
        echo "hh3=$HEN_HOUSE"
    ' "$_sh" "$_cfg" 2>&1)
    _get() { echo "$_out" | sed -n "s/^$1=//p"; }
    _is "$_sh: HEN_HOUSE" "$(_get hh)" "$_hh1"
    _is "$_sh: EGS_HOME" "$(_get home)" "$_tmp/egs-one/egs_home/"
    _is "$_sh: EGS_CONFIG" "$(_get conf)" "$_specs1/gnu.conf"
    _is "$_sh: PATH has scripts/bin" "$(_get path)" yes
    _is "$_sh: no temporary variables left" "$(_get leaked)" 0
    _is "$_sh: sourcing twice adds no duplicate" "$(_get dups)" 1
    _is "$_sh: --apply switches HEN_HOUSE in this shell" "$(_get hh2)" "$_hh2"
    _is "$_sh: --apply switches EGS_HOME" "$(_get home2)" "$_tmp/egs2/egs_home/"
    _is "$_sh: --apply switches EGS_CONFIG" "$(_get conf2)" "$_specs2/other.conf"
    _is "$_sh: old install removed from PATH" "$(_get stale)" no
    _is "$_sh: new install added to PATH" "$(_get path2)" yes
    _is "$_sh: without --apply this shell is unchanged" "$(_get hh3)" "$_hh2"
    egsnrc_set_active_profile one
}
_entry_test sh
_entry_test bash
_entry_test zsh

echo "--- EGSnrc.bash fallbacks and errors"
rm "$_cfg/profiles/one/active_conf"
_out=$(sh -c '. "$1/EGSnrc.bash" && echo "$EGS_CONFIG"' sh "$_cfg" 2>&1)
_is 'first config used without active_conf' "$_out" "$_specs1/debug.conf"
egsnrc_set_active_conf one gnu
egsnrc_set_active_profile nosuch
_check 'missing profile reported' sh -c ". '$_cfg/EGSnrc.bash' 2>&1 | grep -q \"profile 'nosuch' not found\""
_check 'missing profile returns failure' sh -c "! . '$_cfg/EGSnrc.bash' 2>/dev/null"
egsnrc_set_active_profile one

_csh=""
for _c in tcsh csh; do
    if command -v "$_c" >/dev/null 2>&1; then _csh=$_c; break; fi
done
if test -n "$_csh"; then
    echo "--- EGSnrc.csh in $_csh"
    printf 'source "%s/EGSnrc.csh"\necho "hh=$HEN_HOUSE"\necho "home=$EGS_HOME"\necho "conf=$EGS_CONFIG"\nalias egsnrc_reload\n' \
        "$_cfg" > "$_tmp/t.csh"
    _out=$(cd "$_tmp" && "$_csh" -f "$_tmp/t.csh" 2>&1)
    _get() { echo "$_out" | sed -n "s/^$1=//p"; }
    _is "$_csh: HEN_HOUSE" "$(_get hh)" "$_hh1"
    _is "$_csh: EGS_HOME" "$(_get home)" "$_tmp/egs-one/egs_home/"
    _is "$_csh: EGS_CONFIG" "$(_get conf)" "$_specs1/gnu.conf"
    case "$_out" in
        *"/EGSnrc.csh"*) _ok "$_csh: egsnrc_reload alias defined" ;;
        *) _bad "$_csh: egsnrc_reload alias defined" ;;
    esac
    _check "$_csh: no stray file named 2" test ! -e "$_tmp/2"
else
    echo "SKIP: no csh or tcsh installed"
fi

echo "--- profile delete"
_check 'delete refuses the active profile' sh -c "! '$_egsnrc' profile delete one"
_check 'delete another profile' "$_egsnrc" profile delete two
_check 'profile directory removed' test ! -d "$_cfg/profiles/two"

echo "--- migration of a legacy install"
_hh3=$(_make_install "$_tmp/legacy")
printf 'my_machine = linux\nHEN_HOUSE = %s\n' "$_hh3" > "${_hh3}specs/linux.conf"
printf 'CXX = g++\n' > "${_hh3}specs/egspp_linux.conf"
printf 'my_machine = xx\n' > "${_hh3}specs/some_example.conf"
_check 'migrate runs' sh -c "EGS_HOME='$_tmp/legacy/egs_home/' EGS_CONFIG='${_hh3}specs/linux.conf' \
    '${_hh3}scripts/egsnrc_migrate_config' --hen-house '$_hh3'"
_is 'migrated profile is active' "$(egsnrc_read_active_profile)" legacy
_check 'config and companion copied' test -f "$_cfg/profiles/legacy/specs/linux.conf" \
    -a -f "$_cfg/profiles/legacy/specs/egspp_linux.conf"
_check 'example config not copied' test ! -e "$_cfg/profiles/legacy/specs/some_example.conf"
_check 'legacy files left in place' test -f "${_hh3}specs/linux.conf"
_is 'migrated EGS_HOME' "$(egsnrc_read_env_value legacy EGS_HOME)" "$_tmp/legacy/egs_home/"
_out=$(sh -c '. "$1/EGSnrc.bash" && echo "$EGS_CONFIG"' sh "$_cfg" 2>&1)
_is 'migrated profile loads' "$_out" "$_cfg/profiles/legacy/specs/linux.conf"

echo "--- adopting a config from another directory"
mkdir -p "$_tmp/elsewhere"
_make_conf "$_tmp/elsewhere/shared.conf" shared "$_hh1"
touch "$_tmp/elsewhere/egspp_shared.conf"
egsnrc_adopt_config one "$_tmp/elsewhere/shared.conf"
_check 'adopted config and companion' test -f "$_specs1/shared.conf" -a -f "$_specs1/egspp_shared.conf"
_is 'USER_SPEC_DIR follows the copy' "$(egsnrc_conf_value "$_specs1/shared.conf" USER_SPEC_DIR)" "$_specs1/"

echo ""
if test $_fail -eq 0; then
    echo "All XDG config tests passed."
    exit 0
fi
echo "Some tests failed."
exit 1
