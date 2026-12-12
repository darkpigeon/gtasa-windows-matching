/* libvorbisfile's calls the game makes (Audio/AEVorbisDecoder.cpp), for a build with Vorbis's headers but no i386
   libvorbisfile to link (CMakeLists.txt uses this only when pkg-config finds none): every stream fails to open, as a
   damaged file would, so no Vorbis track plays. The real library is a listed dependency (docs/linux-port.md). */
#include <vorbis/vorbisfile.h>

int ov_open_callbacks(void *datasource, OggVorbis_File *vf, const char *initial, long ibytes, ov_callbacks callbacks)
{
    (void)datasource, (void)vf, (void)initial, (void)ibytes, (void)callbacks;
    return OV_EREAD;
}

int ov_clear(OggVorbis_File *vf)
{
    (void)vf;
    return 0;
}

vorbis_info *ov_info(OggVorbis_File *vf, int link)
{
    (void)vf, (void)link;
    return 0;
}

long ov_read(OggVorbis_File *vf, char *buffer, int length, int bigendianp, int word, int sgned, int *bitstream)
{
    (void)vf, (void)buffer, (void)length, (void)bigendianp, (void)word, (void)sgned, (void)bitstream;
    return OV_EREAD;
}

int ov_time_seek(OggVorbis_File *vf, double pos)
{
    (void)vf, (void)pos;
    return OV_ENOSEEK;
}

double ov_time_tell(OggVorbis_File *vf)
{
    (void)vf;
    return 0.0;
}

double ov_time_total(OggVorbis_File *vf, int i)
{
    (void)vf, (void)i;
    return 0.0;
}
