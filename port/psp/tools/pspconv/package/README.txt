GTA San Andreas for the PSP: the port's EBOOTs and the converter
(branch "psp" of darkpigeon/gtasa-windows-matching, docs/psp-port.md; built by .github/workflows/psp.yml)

No game files come with this. You need your own GTA San Andreas PC 1.0.

1. Windows: start SAPSPConverter.exe. Browse to your GTA San Andreas folder, choose
   "Game folder", "ISO file" or "CSO file" and where to make it, your PSP model, the
   textures and the sound, then press Convert. (pspconv.exe is the same from a
   command prompt; linux/pspconv for Linux; run either without arguments for help.)
   Keep EBOOT.PBP, EBOOT-PSP1000.PBP and the assets folder next to the programs.

2. A game folder: copy it into PSP/GAME/ on the Memory Stick (PSP/GAME/GTASA/).
   An ISO or CSO: copy it into ISO/ and start it with a custom firmware that starts
   ISOs (ARK-4, PRO, ME). For the PSP-2000/3000/Go version, turn on the firmware's
   extra memory for it ("Use Extra Memory" in ARK-4, "Force High Memory Layout" in PRO).

The whole game takes a while to convert (the radio, made MP3s, most of it).
Settings: User Files/psp_settings.txt (or PSP/SAVEDATA/GTSA00001SYS from an ISO).

Tested in PPSSPP only so far.

assets/ has the port's own files and, as sa_modern's releases ship them, the game's text data files
with their fixes and the texts built with the new ones (https://github.com/Almamu/sa_data_files;
licenses/sa_data_files-README.md): they take the place of your game's own in what's converted
(data/timecyc.dat's sunlight, for one, which PC 1.0's file hasn't).

shine (the MP3 encoder) is LGPL 2: licenses/shine-COPYING.txt. stb_vorbis is public domain.
