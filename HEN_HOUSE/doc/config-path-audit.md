# EGSnrc configuration path audit

Reference for [issue #1211](https://github.com/nrc-cnrc/EGSnrc/issues/1211):
migrate user session config and user-generated `specs/*.conf` to
`$XDG_CONFIG_HOME/EGSnrc/` (default `~/.config/EGSnrc/`).

## Layout

| Path | Tag | Role |
|------|-----|------|
| `HEN_HOUSE/specs/*.spec`, `*_example.conf` | install-tree | Shared makefile fragments; stay in install |
| `~/.config/EGSnrc/profiles/<name>/specs/*.conf` | user-spec | Machine configs from `configure` |
| `~/.config/EGSnrc/profiles/<name>/env` | user-session | `EGS_HOME=<path>` (plain `KEY=value` data, read by all shells) |
| `~/.config/EGSnrc/profiles/<name>/hen_house` | user-session | Install root for profile |
| `~/.config/EGSnrc/profiles/<name>/active_conf` | user-session | Basename of active machine config |
| `~/.config/EGSnrc/active_profile` | user-session | Currently selected profile name |
| `~/.config/EGSnrc/EGSnrc.bash`, `.csh`, `.fish` | user-session | Shell entry (one RC line) |
| `HEN_HOUSE/specs/egspp_<machine>.conf` | install-tree | Stub that includes `$(USER_SPEC_DIR)egspp_<machine>.conf` |
| `~/.egsnrcrc` | legacy-fallback | Read-only `EGS_HOME` fallback |
| `~/.bashrc` EGS blocks | legacy-fallback | Replaced by XDG one-liner |

## Touch points

| Component | Read / write | Migration |
|-----------|--------------|-----------|
| `HEN_HOUSE/scripts/configure` | writes user `.conf` to XDG; writes profile `env` with default `EGS_HOME` | done |
| `HEN_HOUSE/scripts/configure_c++` | writes `egspp_*.conf` next to main conf, and the stub in `HEN_HOUSE/specs/` | done |
| `HEN_HOUSE/scripts/finalize_egs_foruser` | writes profile `env`, prints one-liner | done |
| `HEN_HOUSE/scripts/egsnrc_config_paths` | XDG path helpers | new |
| `HEN_HOUSE/scripts/egsnrc` | profile CLI (`egsnrc use`, `config use --apply`, `profile delete`, `sync`) | new |
| `HEN_HOUSE/scripts/egsnrc_migrate_config` | legacy → XDG | new |
| `HEN_HOUSE/scripts/egsnrc_bashrc_additions` | sources from XDG if `EGS_CONFIG` unset; `egsnrc` shell function (`--apply` reloads the shell); removes the previous profile from `PATH` | updated |
| `HEN_HOUSE/scripts/egsnrc_cshrc_additions`, `egsnrc_fishrc_additions` | `egsnrc` alias (`egsnrc_reload` in csh) | updated |
| `HEN_HOUSE/scripts/switch_config_bashrc` | config path as before; a profile name → `egsnrc use <profile> --apply` | updated |
| `HEN_HOUSE/gui/egs_configure/egs_install_env.cpp` | GUI XDG profile + shell one-liner (Unix); Windows keeps `HEN_HOUSE\specs` and the registry | done |
| `HEN_HOUSE/gui/egs_inprz`, `egs_gui` | look up configs next to `$EGS_CONFIG` | updated |
| `HEN_HOUSE/pieces/linux/Makefile` | falls back to the directory of `$EGS_CONFIG` | updated |
| `HEN_HOUSE/pieces/windows/build_guis.bat` | `%HEN_HOUSE%\specs` (Windows is unchanged) | unchanged |
| `HEN_HOUSE/doc/.../egsnrc_system_considerations.tex` | user manual XDG section | done |
| `HEN_HOUSE/scripts/compile_user_code` | uses `EGS_CONFIG` env | unchanged |
| `HEN_HOUSE/specs/all_common.spec` | `USER_SPEC_DIR` default for egspp includes | updated |
| Makefiles (in-tree and out-of-tree) | keep `include $(SPEC_DIR)egspp_$(my_machine).conf`; resolved through the stub | unchanged |

## Primary UX

```bash
egsnrc use clrp-dev      # switch parallel install (new terminals)
egsnrc use clrp-dev --apply      # switch and reload current shell
egsnrc list              # list profiles
egsnrc config use debug  # switch machine config within profile
egsnrc config use debug --apply  # switch and reload current shell
egsnrc profile delete oldname    # remove profile (--force if active)
egsnrc sync              # refresh Makefiles from HEN_HOUSE → EGS_HOME
egsnrc sync user-codes egs_app  # full re-copy of one user code
```

Shell RC one-liner:

```bash
[ -f "${XDG_CONFIG_HOME:-$HOME/.config}/EGSnrc/EGSnrc.bash" ] && \
  . "${XDG_CONFIG_HOME:-$HOME/.config}/EGSnrc/EGSnrc.bash"
```
