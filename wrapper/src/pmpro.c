/* PMPRO62F.dll has no code of its own: coldshdw.exe imports SciTech PM by ordinal (16, 26), and both exports are
   forwarded to WDIR62F.dll. */
#pragma comment(linker, "/export:PM_mapPhysicalAddr=WDIR62F.PM_mapPhysicalAddr,@16")
#pragma comment(linker, "/export:PM_int86=WDIR62F.PM_int86,@26")
