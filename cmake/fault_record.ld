/* Inserted after BSS in a build-directory copy of the CubeMX linker script. */
.fault_record (NOLOAD) : ALIGN(8)
{
  KEEP(*(.fault_record))
  . = ALIGN(8);
} > DTCMRAM

ASSERT(ADDR(.fault_record) >= ORIGIN(DTCMRAM), "fault record must be in DTCM")
ASSERT(ADDR(.fault_record) + SIZEOF(.fault_record) <= _sstack,
       "fault record overlaps the main stack")
