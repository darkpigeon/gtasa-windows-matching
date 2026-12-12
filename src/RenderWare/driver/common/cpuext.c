#include <string.h>

#include <windows.h>

#include <rwcore.h>

#include "portcpu.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/common/cpuext.c#1 $";

/* CPU feature queries (the SDK's driver/common/cpuext.obj in rwcore.lib, stamped 48 build 9044, which has the same bytes
   as the game). Android's cpuext.cpp has the names and signatures, with no x86 to ask; the bodies are inline cpuid from
   the asm */

/* cpuid's own numbers: leaf 0 gives the vendor (12 characters in ebx, edx, ecx), leaf 1 the family and model (eax's
   bits 8-11 and 4-7) and the feature bits in edx, the extended leaves 0x80000002-4 the 48-character brand string and
   0x80000001 AMD's extended features (bit 31 3DNow!). The family and model cases are Intel's and AMD's numbers for the
   processors their strings name, and the Windows versions (5.2, 5.1, 5.0, 4.x; 4.0, 4.10, 4.90) are those of the
   names printed beside them. 0x00200000 is EFLAGS' ID bit, which can be toggled where cpuid exists */
#define CPUIDFEATUREMMX 0x00800000 /* real name unknown: cpuid 1's edx bit 23 */
#define CPUIDFEATURESSEORSSE2 0x06000000 /* real name unknown: cpuid 1's edx bits 25 (SSE) and 26 (SSE2) */
#define CPUIDFEATURESSE2 0x04000000 /* real name unknown: cpuid 1's edx bit 26 */
#define CPUIDEXTFEATURE3DNOW (1 << 31) /* real name unknown: cpuid 0x80000001's edx bit 31, signed (see below) */

/* cpuid's leaves (#4452): the vendor, the family and model with the feature bits, AMD's extended signature and
   features, and the first of the brand string's three. The asm keeps the original's immediates (0x80000000 too, the
   highest extended leaf, which only the asm asks for) */
#define CPUIDLEAFVENDOR 0 /* real name unknown */
#define CPUIDLEAFFEATURES 1 /* real name unknown */
#define CPUIDLEAFEXTFEATURES 0x80000001 /* real name unknown */
#define CPUIDLEAFBRAND 0x80000002 /* real name unknown */

/* The ports' _rwPortCPUID fills regs with eax, ebx, ecx and edx (portcpu.h) */
#define CPUIDNUMREGS 4 /* real name unknown */
#define CPUIDREGEAX 0 /* real name unknown */
#define CPUIDREGEBX 1 /* real name unknown */
#define CPUIDREGECX 2 /* real name unknown */
#define CPUIDREGEDX 3 /* real name unknown */

/* The vendor string's 12 characters and the brand string's 48 (16 a leaf) */
#define CPUIDVENDORLENGTH 12 /* real name unknown */
#define CPUIDBRANDLENGTH 48 /* real name unknown */

/* The processor families _rwCPUGetCPUName tells apart, Intel's and AMD's alike: the 486s, the Pentium and K5/K6, the
   Pentium Pro to III and the Athlon, and the Pentium 4 */
#define CPUIDFAMILY486 4 /* real name unknown */
#define CPUIDFAMILY586 5 /* real name unknown */
#define CPUIDFAMILY686 6 /* real name unknown */
#define CPUIDFAMILYPENTIUM4 15 /* real name unknown */

/* The bare numbers left (#4452): the model cases, which the names printed beside them say; the signature's family and
   model nibbles (`>> 8`, `>> 4`, `& 0x0f`); the Windows versions, whose names are printed beside them too; and the
   asm's immediates and offsets, as the original has them */

/* The processor's name, as text: the brand string where cpuid has one, or else a name from the vendor, family and
   model. Android's cpuext.cpp has the signature, with no x86 to ask; the body is from the asm. AMD's family 6 model 4
   has a case of its own with the same strcpy as the default (the SDK object's labels share one block for them, but the
   jump table keeps an entry for 4): with `case 4: default:` on one body VC6 makes a compare chain of cases 1 to 3 */
void _rwCPUGetCPUName(RwChar *cpuName)
{
    RwInt32 result;

    cpuName[0] = '\0';
    result = 0;

    /* the ports' (#4472): cpuid as an intrinsic (every x86-64 processor has it) */
    {
        unsigned int regs[CPUIDNUMREGS];

        result = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
    }

    if (result)
    {

        result = 0;

        /* the brand string, with its leading spaces taken off, or else the vendor's name, which only that sets result for */
        {
            unsigned int regs[CPUIDNUMREGS];
            RwInt32 spaces;

            if (_rwPortCPUID(CPUIDLEAFBRAND + 2, regs))
            {
                _rwPortCPUID(CPUIDLEAFBRAND, regs);
                memcpy(cpuName, regs, sizeof(regs));
                _rwPortCPUID(CPUIDLEAFBRAND + 1, regs);
                memcpy(cpuName + sizeof(regs), regs, sizeof(regs));
                _rwPortCPUID(CPUIDLEAFBRAND + 2, regs);
                memcpy(cpuName + 2 * sizeof(regs), regs, sizeof(regs));
                cpuName[CPUIDBRANDLENGTH] = '\0';

                for (spaces = 0; cpuName[spaces] == ' '; spaces++)
                    ;

                if (spaces)
                {
                    memmove(cpuName, cpuName + spaces, CPUIDBRANDLENGTH + 1 - spaces);
                }
            }
            else
            {
                _rwPortCPUID(CPUIDLEAFVENDOR, regs);
                memcpy(cpuName, &regs[CPUIDREGEBX], sizeof(regs[0]));
                memcpy(cpuName + sizeof(regs[0]), &regs[CPUIDREGEDX], sizeof(regs[0]));
                memcpy(cpuName + 2 * sizeof(regs[0]), &regs[CPUIDREGECX], sizeof(regs[0]));
                cpuName[CPUIDVENDORLENGTH] = '\0';
                result = 1;
            }
        }


        if (result)
        {
            RwInt32 family;
            RwInt32 model;
            RwInt32 haveCPUID;
            RwInt32 *pFamily;
            RwInt32 *pModel;

            pModel = &model;
            pFamily = &family;
            family = 0;
            model = 0;
            haveCPUID = 0;

            {
                unsigned int regs[CPUIDNUMREGS];

                haveCPUID = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
            }

            if (haveCPUID)
            {
                /* the extended signature if there is one, or else the standard one */
                {
                    unsigned int regs[CPUIDNUMREGS];

                    if (!_rwPortCPUID(CPUIDLEAFEXTFEATURES, regs) || !regs[CPUIDREGEAX])
                    {
                        _rwPortCPUID(CPUIDLEAFFEATURES, regs);
                    }

                    *pFamily = (RwInt32)((regs[CPUIDREGEAX] >> 8) & 0x0f);
                    *pModel = (RwInt32)((regs[CPUIDREGEAX] >> 4) & 0x0f);
                }
            }

            if (!memcmp(cpuName, "GenuineIntel", CPUIDVENDORLENGTH))
            {
                switch (family)
                {
                    case CPUIDFAMILY486:
                        strcpy(cpuName, "Intel 486");
                        break;
                    case CPUIDFAMILY586:
                        if (model == 4 || model == 8)
                        {
                            strcpy(cpuName, "Intel Pentium MMX");
                        }
                        else
                        {
                            strcpy(cpuName, "Intel Pentium");
                        }
                        break;
                    case CPUIDFAMILY686:
                        switch (model)
                        {
                            case 0:
                            case 1:
                                strcpy(cpuName, "Intel Pentium Pro");
                                break;
                            case 3:
                            case 5:
                                strcpy(cpuName, "Intel Pentium II");
                                break;
                            case 6:
                                strcpy(cpuName, "Intel Celeron");
                                break;
                            case 7:
                            case 8:
                                strcpy(cpuName, "Intel Pentium III");
                                break;
                            case 10:
                                strcpy(cpuName, "Intel Pentium III Xeon");
                                break;
                        }
                        break;
                    case CPUIDFAMILYPENTIUM4:
                        strcpy(cpuName, "Intel Pentium 4");
                        break;
                }
            }
            else if (!memcmp(cpuName, "AuthenticAMD", CPUIDVENDORLENGTH) ||
                     !memcmp(cpuName, "AMD ISBETTER", CPUIDVENDORLENGTH))
            {
                switch (family)
                {
                    case CPUIDFAMILY486:
                        strcpy(cpuName, "AMD 486");
                        break;
                    case CPUIDFAMILY586:
                        switch (model)
                        {
                            case 0:
                            case 1:
                            case 2:
                            case 3:
                                strcpy(cpuName, "AMD K5");
                                break;
                            case 4:
                            case 5:
                            case 6:
                            case 7:
                                strcpy(cpuName, "AMD K6");
                                break;
                            case 8:
                                strcpy(cpuName, "AMD K6 2");
                                break;
                            case 9:
                            case 13:
                                strcpy(cpuName, "AMD K6 III");
                                break;
                        }
                        break;
                    case CPUIDFAMILY686:
                        switch (model)
                        {
                            case 1:
                            case 2:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                            case 3:
                                strcpy(cpuName, "AMD Duron");
                                break;
                            case 4:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                            default:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                        }
                        break;
                }
            }
        }
    }
}

RwBool _rwCPUHaveMMX(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

    /* whether EFLAGS' ID bit can be toggled, which is whether there's cpuid. pushf and popf are the 16-bit forms, as in
       the original, so this only ever sees the low word of EFLAGS */
    {
        unsigned int regs[CPUIDNUMREGS];

        features = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
    }

    if (features)
    {
        features = 0;

        {
            unsigned int regs[CPUIDNUMREGS];

            _rwPortCPUID(CPUIDLEAFFEATURES, regs);
            features = regs[CPUIDREGEDX];
        }

        result = (features & CPUIDFEATUREMMX) != 0;
    }

    return result;
}

RwBool _rwCPUHaveSSE(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

    {
        unsigned int regs[CPUIDNUMREGS];

        features = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
    }

    if (features)
    {
        features = 0;

        {
            unsigned int regs[CPUIDNUMREGS];

            _rwPortCPUID(CPUIDLEAFFEATURES, regs);
            features = regs[CPUIDREGEDX];
        }

        result = (features & CPUIDFEATURESSEORSSE2) != 0;
    }

    return result;
}

RwBool _rwCPUHaveSSE2(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

    {
        unsigned int regs[CPUIDNUMREGS];

        features = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
    }

    if (features)
    {
        features = 0;

        {
            unsigned int regs[CPUIDNUMREGS];

            _rwPortCPUID(CPUIDLEAFFEATURES, regs);
            features = regs[CPUIDREGEDX];
        }

        result = (features & CPUIDFEATURESSE2) != 0;
    }

    return result;
}

/* features signed and bit 31 as (1 << 31), where the other three tests have an RwUInt32 and a hex mask. The SDK's
   cpuext.obj tests bit 31 with and/neg/sbb/neg, and under VC6 9044, that object's compiler, every unsigned form (!= 0,
   ?:, an if, 1UL << 31, 0x80000000L) gives a shr by 31, 0x7a bytes against 0x90; only a signed variable with a signed
   mask keeps the and. The siblings test lower bits, where signedness changes no code */
RwBool _rwCPUHave3DNow(void)
{
    RwInt32 features = 0;
    RwBool result = FALSE;

    {
        unsigned int regs[CPUIDNUMREGS];

        features = _rwPortCPUID(CPUIDLEAFVENDOR, regs);
    }

    if (features)
    {
        features = 0;

        /* whether there are extended functions */
        {
            unsigned int regs[CPUIDNUMREGS];

            features = _rwPortCPUID(CPUIDLEAFEXTFEATURES, regs);
        }

        if (features)
        {
            features = 0;

            {
                unsigned int regs[CPUIDNUMREGS];

                _rwPortCPUID(CPUIDLEAFEXTFEATURES, regs);
                features = (RwInt32)regs[CPUIDREGEDX];
            }

            result = (features & CPUIDEXTFEATURE3DNOW) != 0;
        }
    }

    return result;
}

/* The operating system's name and version, as text: in the SDK's object, not in Android's */
RwBool _rwCPUGetOSName(RwChar *osName)
{
    OSVERSIONINFOEX osvi;
    BOOL bOsVersionInfoEx;

    osName[0] = '\0';

    memset(&osvi, 0, sizeof(OSVERSIONINFOEX));
    osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);

    if (!(bOsVersionInfoEx = GetVersionEx((OSVERSIONINFO *)&osvi)))
    {
        osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
        if (!GetVersionEx((OSVERSIONINFO *)&osvi))
        {
            return FALSE;
        }
    }

    switch (osvi.dwPlatformId)
    {
        case VER_PLATFORM_WIN32_NT:
        {
            if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 2)
            {
                osName += rwsprintf(osName, "Microsoft Windows .NET Server 2003 family, ");
            }
            else if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 1)
            {
                osName += rwsprintf(osName, "Microsoft Windows XP ");
            }
            else if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 0)
            {
                osName += rwsprintf(osName, "Microsoft Windows 2000 ");
            }
            else if (osvi.dwMajorVersion <= 4)
            {
                osName += rwsprintf(osName, "Microsoft Windows NT ");
            }

            if (osvi.dwMajorVersion <= 4)
            {
                osName += rwsprintf(osName, "%d.%d ", osvi.dwMajorVersion, osvi.dwMinorVersion);
            }

            if (bOsVersionInfoEx && osvi.wServicePackMajor)
            {
                if (osvi.wServicePackMinor)
                {
                    rwsprintf(osName, "Service Pack %d.%d", osvi.wServicePackMajor, osvi.wServicePackMinor);
                }
                else
                {
                    rwsprintf(osName, "Service Pack %d", osvi.wServicePackMajor);
                }
            }
            break;
        }

        case VER_PLATFORM_WIN32_WINDOWS:
        {
            if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 0)
            {
                osName += rwsprintf(osName, "Microsoft Windows 95 ");
                if (osvi.szCSDVersion[1] == 'C' || osvi.szCSDVersion[1] == 'B')
                {
                    rwsprintf(osName, "OSR2 ");
                }
            }
            else if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 10)
            {
                osName += rwsprintf(osName, "Microsoft Windows 98 ");
                if (osvi.szCSDVersion[1] == 'A')
                {
                    rwsprintf(osName, "SE ");
                }
            }
            else if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 90)
            {
                rwsprintf(osName, "Microsoft Windows Millennium Edition");
            }
            break;
        }
    }

    return TRUE;
}
