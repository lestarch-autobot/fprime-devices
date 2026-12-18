####
# Types of the companding table: the table values and the port that copies them.
#
# The module depends on the framework only, so that the owner of the table and its users share it.
####
register_fprime_module(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/CompandTypes.fpp"
)
