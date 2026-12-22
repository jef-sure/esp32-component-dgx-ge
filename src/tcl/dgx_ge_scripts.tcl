# The scripts of a game are compiled into its pack, by the engine's packer, and DGX, which leaves out of the firmware what
# no module of the build uses, does not see them. This module is compiled in their place: a class, as every kind of actors
# is one, and with it the commands they call (dgx_ge_params_of_pack of project_include.cmake). No game loads it.
oo::class create DGX_GE_SCRIPTS {
    method nothing {} {}
}
