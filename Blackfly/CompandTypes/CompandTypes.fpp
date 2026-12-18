module Blackfly {

  @ Number of values of the companding table: one for each 12-bit sample value
  constant CompandTableSize = 4096

  @ The companding table: element n is the 8-bit value of the 12-bit sample value n
  array CompandTableValues = [CompandTableSize] U8

  @ Copy the loaded companding table and its CRC-32 to the caller. Returns true when a table is loaded; when none
  @ is loaded it returns false, fills values with zeros and sets crc to 0. The call does no file work.
  port CompandTableGet(
    ref values: CompandTableValues @< The 4096 table values, in sample order
    ref crc: U32 @< CRC-32 of the 4096 values as bytes in order
  ) -> bool

}
