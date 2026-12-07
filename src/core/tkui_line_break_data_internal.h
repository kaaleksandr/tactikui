/** @file tkui_line_break_data_internal.h
 * @brief UAX #14 rev. 55, Unicode 17.0.0; Create tools/generate-line-break.py.
 * Unicode data: Copyright © 1991-2026 Unicode, Inc.; Unicode License V3.
 * License and sources: third_party/unicode/LICENSE.txt and README.md.
 * Do not edit. LB1 is resolved. Bits 0..5 encode the class, bit 6 EastAsian,
 * 7 Pi, 8 Pf, 9 Extended_Pictographic & Cn, 10 Dotted_Circle.
 */
#ifndef TACTIK_CORE_INTERNAL_TKUI_LINE_BREAK_DATA_H
#define TACTIK_CORE_INTERNAL_TKUI_LINE_BREAK_DATA_H

/** @brief Resolved LB1 classes. AL=0 is also the default. */
enum line_break_class
{
    LB_AL,
    LB_AK,
    LB_AP,
    LB_AS,
    LB_B2,
    LB_BA,
    LB_BB,
    LB_BK,
    LB_CB,
    LB_CL,
    LB_CM,
    LB_CP,
    LB_CR,
    LB_EB,
    LB_EM,
    LB_EX,
    LB_GL,
    LB_H2,
    LB_H3,
    LB_HH,
    LB_HL,
    LB_HY,
    LB_ID,
    LB_IN,
    LB_IS,
    LB_JL,
    LB_JT,
    LB_JV,
    LB_LF,
    LB_NL,
    LB_NS,
    LB_NU,
    LB_OP,
    LB_PO,
    LB_PR,
    LB_QU,
    LB_RI,
    LB_SP,
    LB_SY,
    LB_VF,
    LB_VI,
    LB_WJ,
    LB_ZW,
    LB_ZWJ,
};

// clang-format off
static const line_break_range line_break_ranges[] =
{
    {
        0x000000u, 0x000008u, 10u
    },
    {
        0x000009u, 0x000009u, 5u
    },
    {
        0x00000Au, 0x00000Au, 28u
    },
    {
        0x00000Bu, 0x00000Cu, 7u
    },
    {
        0x00000Du, 0x00000Du, 12u
    },
    {
        0x00000Eu, 0x00001Fu, 10u
    },
    {
        0x000020u, 0x000020u, 37u
    },
    {
        0x000021u, 0x000021u, 15u
    },
    {
        0x000022u, 0x000022u, 35u
    },
    {
        0x000024u, 0x000024u, 34u
    },
    {
        0x000025u, 0x000025u, 33u
    },
    {
        0x000027u, 0x000027u, 35u
    },
    {
        0x000028u, 0x000028u, 32u
    },
    {
        0x000029u, 0x000029u, 11u
    },
    {
        0x00002Bu, 0x00002Bu, 34u
    },
    {
        0x00002Cu, 0x00002Cu, 24u
    },
    {
        0x00002Du, 0x00002Du, 21u
    },
    {
        0x00002Eu, 0x00002Eu, 24u
    },
    {
        0x00002Fu, 0x00002Fu, 38u
    },
    {
        0x000030u, 0x000039u, 31u
    },
    {
        0x00003Au, 0x00003Bu, 24u
    },
    {
        0x00003Fu, 0x00003Fu, 15u
    },
    {
        0x00005Bu, 0x00005Bu, 32u
    },
    {
        0x00005Cu, 0x00005Cu, 34u
    },
    {
        0x00005Du, 0x00005Du, 11u
    },
    {
        0x00007Bu, 0x00007Bu, 32u
    },
    {
        0x00007Cu, 0x00007Cu, 5u
    },
    {
        0x00007Du, 0x00007Du, 9u
    },
    {
        0x00007Fu, 0x000084u, 10u
    },
    {
        0x000085u, 0x000085u, 29u
    },
    {
        0x000086u, 0x00009Fu, 10u
    },
    {
        0x0000A0u, 0x0000A0u, 16u
    },
    {
        0x0000A1u, 0x0000A1u, 32u
    },
    {
        0x0000A2u, 0x0000A2u, 33u
    },
    {
        0x0000A3u, 0x0000A5u, 34u
    },
    {
        0x0000ABu, 0x0000ABu, 163u
    },
    {
        0x0000ADu, 0x0000ADu, 5u
    },
    {
        0x0000B0u, 0x0000B0u, 33u
    },
    {
        0x0000B1u, 0x0000B1u, 34u
    },
    {
        0x0000B4u, 0x0000B4u, 6u
    },
    {
        0x0000BBu, 0x0000BBu, 291u
    },
    {
        0x0000BFu, 0x0000BFu, 32u
    },
    {
        0x0002C8u, 0x0002C8u, 6u
    },
    {
        0x0002CCu, 0x0002CCu, 6u
    },
    {
        0x0002DFu, 0x0002DFu, 6u
    },
    {
        0x000300u, 0x00035Bu, 10u
    },
    {
        0x00035Cu, 0x000362u, 16u
    },
    {
        0x000363u, 0x00036Fu, 10u
    },
    {
        0x00037Eu, 0x00037Eu, 24u
    },
    {
        0x000483u, 0x000489u, 10u
    },
    {
        0x000589u, 0x000589u, 24u
    },
    {
        0x00058Au, 0x00058Au, 19u
    },
    {
        0x00058Fu, 0x00058Fu, 34u
    },
    {
        0x000591u, 0x0005BDu, 10u
    },
    {
        0x0005BEu, 0x0005BEu, 19u
    },
    {
        0x0005BFu, 0x0005BFu, 10u
    },
    {
        0x0005C1u, 0x0005C2u, 10u
    },
    {
        0x0005C4u, 0x0005C5u, 10u
    },
    {
        0x0005C6u, 0x0005C6u, 15u
    },
    {
        0x0005C7u, 0x0005C7u, 10u
    },
    {
        0x0005D0u, 0x0005EAu, 20u
    },
    {
        0x0005EFu, 0x0005F2u, 20u
    },
    {
        0x000600u, 0x000605u, 31u
    },
    {
        0x000609u, 0x00060Bu, 33u
    },
    {
        0x00060Cu, 0x00060Du, 24u
    },
    {
        0x000610u, 0x00061Au, 10u
    },
    {
        0x00061Bu, 0x00061Bu, 15u
    },
    {
        0x00061Cu, 0x00061Cu, 10u
    },
    {
        0x00061Du, 0x00061Fu, 15u
    },
    {
        0x00064Bu, 0x00065Fu, 10u
    },
    {
        0x000660u, 0x000669u, 31u
    },
    {
        0x00066Au, 0x00066Au, 33u
    },
    {
        0x00066Bu, 0x00066Cu, 31u
    },
    {
        0x000670u, 0x000670u, 10u
    },
    {
        0x0006D4u, 0x0006D4u, 15u
    },
    {
        0x0006D6u, 0x0006DCu, 10u
    },
    {
        0x0006DDu, 0x0006DDu, 31u
    },
    {
        0x0006DFu, 0x0006E4u, 10u
    },
    {
        0x0006E7u, 0x0006E8u, 10u
    },
    {
        0x0006EAu, 0x0006EDu, 10u
    },
    {
        0x0006F0u, 0x0006F9u, 31u
    },
    {
        0x000711u, 0x000711u, 10u
    },
    {
        0x000730u, 0x00074Au, 10u
    },
    {
        0x0007A6u, 0x0007B0u, 10u
    },
    {
        0x0007C0u, 0x0007C9u, 31u
    },
    {
        0x0007EBu, 0x0007F3u, 10u
    },
    {
        0x0007F8u, 0x0007F8u, 24u
    },
    {
        0x0007F9u, 0x0007F9u, 15u
    },
    {
        0x0007FDu, 0x0007FDu, 10u
    },
    {
        0x0007FEu, 0x0007FFu, 34u
    },
    {
        0x000816u, 0x000819u, 10u
    },
    {
        0x00081Bu, 0x000823u, 10u
    },
    {
        0x000825u, 0x000827u, 10u
    },
    {
        0x000829u, 0x00082Du, 10u
    },
    {
        0x000859u, 0x00085Bu, 10u
    },
    {
        0x000890u, 0x000891u, 31u
    },
    {
        0x000897u, 0x00089Fu, 10u
    },
    {
        0x0008CAu, 0x0008E1u, 10u
    },
    {
        0x0008E2u, 0x0008E2u, 31u
    },
    {
        0x0008E3u, 0x000903u, 10u
    },
    {
        0x00093Au, 0x00093Cu, 10u
    },
    {
        0x00093Eu, 0x00094Fu, 10u
    },
    {
        0x000951u, 0x000957u, 10u
    },
    {
        0x000962u, 0x000963u, 10u
    },
    {
        0x000964u, 0x000965u, 5u
    },
    {
        0x000966u, 0x00096Fu, 31u
    },
    {
        0x000981u, 0x000983u, 10u
    },
    {
        0x0009BCu, 0x0009BCu, 10u
    },
    {
        0x0009BEu, 0x0009C4u, 10u
    },
    {
        0x0009C7u, 0x0009C8u, 10u
    },
    {
        0x0009CBu, 0x0009CDu, 10u
    },
    {
        0x0009D7u, 0x0009D7u, 10u
    },
    {
        0x0009E2u, 0x0009E3u, 10u
    },
    {
        0x0009E6u, 0x0009EFu, 31u
    },
    {
        0x0009F2u, 0x0009F3u, 33u
    },
    {
        0x0009F9u, 0x0009F9u, 33u
    },
    {
        0x0009FBu, 0x0009FBu, 34u
    },
    {
        0x0009FEu, 0x0009FEu, 10u
    },
    {
        0x000A01u, 0x000A03u, 10u
    },
    {
        0x000A3Cu, 0x000A3Cu, 10u
    },
    {
        0x000A3Eu, 0x000A42u, 10u
    },
    {
        0x000A47u, 0x000A48u, 10u
    },
    {
        0x000A4Bu, 0x000A4Du, 10u
    },
    {
        0x000A51u, 0x000A51u, 10u
    },
    {
        0x000A66u, 0x000A6Fu, 31u
    },
    {
        0x000A70u, 0x000A71u, 10u
    },
    {
        0x000A75u, 0x000A75u, 10u
    },
    {
        0x000A81u, 0x000A83u, 10u
    },
    {
        0x000ABCu, 0x000ABCu, 10u
    },
    {
        0x000ABEu, 0x000AC5u, 10u
    },
    {
        0x000AC7u, 0x000AC9u, 10u
    },
    {
        0x000ACBu, 0x000ACDu, 10u
    },
    {
        0x000AE2u, 0x000AE3u, 10u
    },
    {
        0x000AE6u, 0x000AEFu, 31u
    },
    {
        0x000AF1u, 0x000AF1u, 34u
    },
    {
        0x000AFAu, 0x000AFFu, 10u
    },
    {
        0x000B01u, 0x000B03u, 10u
    },
    {
        0x000B3Cu, 0x000B3Cu, 10u
    },
    {
        0x000B3Eu, 0x000B44u, 10u
    },
    {
        0x000B47u, 0x000B48u, 10u
    },
    {
        0x000B4Bu, 0x000B4Du, 10u
    },
    {
        0x000B55u, 0x000B57u, 10u
    },
    {
        0x000B62u, 0x000B63u, 10u
    },
    {
        0x000B66u, 0x000B6Fu, 31u
    },
    {
        0x000B82u, 0x000B82u, 10u
    },
    {
        0x000BBEu, 0x000BC2u, 10u
    },
    {
        0x000BC6u, 0x000BC8u, 10u
    },
    {
        0x000BCAu, 0x000BCDu, 10u
    },
    {
        0x000BD7u, 0x000BD7u, 10u
    },
    {
        0x000BE6u, 0x000BEFu, 31u
    },
    {
        0x000BF9u, 0x000BF9u, 34u
    },
    {
        0x000C00u, 0x000C04u, 10u
    },
    {
        0x000C3Cu, 0x000C3Cu, 10u
    },
    {
        0x000C3Eu, 0x000C44u, 10u
    },
    {
        0x000C46u, 0x000C48u, 10u
    },
    {
        0x000C4Au, 0x000C4Du, 10u
    },
    {
        0x000C55u, 0x000C56u, 10u
    },
    {
        0x000C62u, 0x000C63u, 10u
    },
    {
        0x000C66u, 0x000C6Fu, 31u
    },
    {
        0x000C77u, 0x000C77u, 6u
    },
    {
        0x000C81u, 0x000C83u, 10u
    },
    {
        0x000C84u, 0x000C84u, 6u
    },
    {
        0x000CBCu, 0x000CBCu, 10u
    },
    {
        0x000CBEu, 0x000CC4u, 10u
    },
    {
        0x000CC6u, 0x000CC8u, 10u
    },
    {
        0x000CCAu, 0x000CCDu, 10u
    },
    {
        0x000CD5u, 0x000CD6u, 10u
    },
    {
        0x000CE2u, 0x000CE3u, 10u
    },
    {
        0x000CE6u, 0x000CEFu, 31u
    },
    {
        0x000CF3u, 0x000CF3u, 10u
    },
    {
        0x000D00u, 0x000D03u, 10u
    },
    {
        0x000D3Bu, 0x000D3Cu, 10u
    },
    {
        0x000D3Eu, 0x000D44u, 10u
    },
    {
        0x000D46u, 0x000D48u, 10u
    },
    {
        0x000D4Au, 0x000D4Du, 10u
    },
    {
        0x000D57u, 0x000D57u, 10u
    },
    {
        0x000D62u, 0x000D63u, 10u
    },
    {
        0x000D66u, 0x000D6Fu, 31u
    },
    {
        0x000D79u, 0x000D79u, 33u
    },
    {
        0x000D81u, 0x000D83u, 10u
    },
    {
        0x000DCAu, 0x000DCAu, 10u
    },
    {
        0x000DCFu, 0x000DD4u, 10u
    },
    {
        0x000DD6u, 0x000DD6u, 10u
    },
    {
        0x000DD8u, 0x000DDFu, 10u
    },
    {
        0x000DE6u, 0x000DEFu, 31u
    },
    {
        0x000DF2u, 0x000DF3u, 10u
    },
    {
        0x000E31u, 0x000E31u, 10u
    },
    {
        0x000E34u, 0x000E3Au, 10u
    },
    {
        0x000E3Fu, 0x000E3Fu, 34u
    },
    {
        0x000E47u, 0x000E4Eu, 10u
    },
    {
        0x000E50u, 0x000E59u, 31u
    },
    {
        0x000E5Au, 0x000E5Bu, 5u
    },
    {
        0x000EB1u, 0x000EB1u, 10u
    },
    {
        0x000EB4u, 0x000EBCu, 10u
    },
    {
        0x000EC8u, 0x000ECEu, 10u
    },
    {
        0x000ED0u, 0x000ED9u, 31u
    },
    {
        0x000F01u, 0x000F04u, 6u
    },
    {
        0x000F06u, 0x000F07u, 6u
    },
    {
        0x000F08u, 0x000F08u, 16u
    },
    {
        0x000F09u, 0x000F0Au, 6u
    },
    {
        0x000F0Bu, 0x000F0Bu, 5u
    },
    {
        0x000F0Cu, 0x000F0Cu, 16u
    },
    {
        0x000F0Du, 0x000F11u, 15u
    },
    {
        0x000F12u, 0x000F12u, 16u
    },
    {
        0x000F14u, 0x000F14u, 15u
    },
    {
        0x000F18u, 0x000F19u, 10u
    },
    {
        0x000F20u, 0x000F29u, 31u
    },
    {
        0x000F34u, 0x000F34u, 5u
    },
    {
        0x000F35u, 0x000F35u, 10u
    },
    {
        0x000F37u, 0x000F37u, 10u
    },
    {
        0x000F39u, 0x000F39u, 10u
    },
    {
        0x000F3Au, 0x000F3Au, 32u
    },
    {
        0x000F3Bu, 0x000F3Bu, 9u
    },
    {
        0x000F3Cu, 0x000F3Cu, 32u
    },
    {
        0x000F3Du, 0x000F3Du, 9u
    },
    {
        0x000F3Eu, 0x000F3Fu, 10u
    },
    {
        0x000F71u, 0x000F7Eu, 10u
    },
    {
        0x000F7Fu, 0x000F7Fu, 5u
    },
    {
        0x000F80u, 0x000F84u, 10u
    },
    {
        0x000F85u, 0x000F85u, 5u
    },
    {
        0x000F86u, 0x000F87u, 10u
    },
    {
        0x000F8Du, 0x000F97u, 10u
    },
    {
        0x000F99u, 0x000FBCu, 10u
    },
    {
        0x000FBEu, 0x000FBFu, 5u
    },
    {
        0x000FC6u, 0x000FC6u, 10u
    },
    {
        0x000FD0u, 0x000FD1u, 6u
    },
    {
        0x000FD2u, 0x000FD2u, 5u
    },
    {
        0x000FD3u, 0x000FD3u, 6u
    },
    {
        0x000FD9u, 0x000FDAu, 16u
    },
    {
        0x00102Bu, 0x00103Eu, 10u
    },
    {
        0x001040u, 0x001049u, 31u
    },
    {
        0x00104Au, 0x00104Bu, 5u
    },
    {
        0x001056u, 0x001059u, 10u
    },
    {
        0x00105Eu, 0x001060u, 10u
    },
    {
        0x001062u, 0x001064u, 10u
    },
    {
        0x001067u, 0x00106Du, 10u
    },
    {
        0x001071u, 0x001074u, 10u
    },
    {
        0x001082u, 0x00108Du, 10u
    },
    {
        0x00108Fu, 0x00108Fu, 10u
    },
    {
        0x001090u, 0x001099u, 31u
    },
    {
        0x00109Au, 0x00109Du, 10u
    },
    {
        0x001100u, 0x00115Fu, 89u
    },
    {
        0x001160u, 0x0011A7u, 27u
    },
    {
        0x0011A8u, 0x0011FFu, 26u
    },
    {
        0x00135Du, 0x00135Fu, 10u
    },
    {
        0x001361u, 0x001361u, 5u
    },
    {
        0x001400u, 0x001400u, 19u
    },
    {
        0x001680u, 0x001680u, 5u
    },
    {
        0x00169Bu, 0x00169Bu, 32u
    },
    {
        0x00169Cu, 0x00169Cu, 9u
    },
    {
        0x0016EBu, 0x0016EDu, 5u
    },
    {
        0x001712u, 0x001715u, 10u
    },
    {
        0x001732u, 0x001734u, 10u
    },
    {
        0x001735u, 0x001736u, 5u
    },
    {
        0x001752u, 0x001753u, 10u
    },
    {
        0x001772u, 0x001773u, 10u
    },
    {
        0x0017B4u, 0x0017D3u, 10u
    },
    {
        0x0017D4u, 0x0017D5u, 5u
    },
    {
        0x0017D6u, 0x0017D6u, 30u
    },
    {
        0x0017D8u, 0x0017D8u, 5u
    },
    {
        0x0017DAu, 0x0017DAu, 5u
    },
    {
        0x0017DBu, 0x0017DBu, 34u
    },
    {
        0x0017DDu, 0x0017DDu, 10u
    },
    {
        0x0017E0u, 0x0017E9u, 31u
    },
    {
        0x001802u, 0x001803u, 15u
    },
    {
        0x001804u, 0x001805u, 5u
    },
    {
        0x001806u, 0x001806u, 6u
    },
    {
        0x001808u, 0x001809u, 15u
    },
    {
        0x00180Bu, 0x00180Du, 10u
    },
    {
        0x00180Eu, 0x00180Eu, 16u
    },
    {
        0x00180Fu, 0x00180Fu, 10u
    },
    {
        0x001810u, 0x001819u, 31u
    },
    {
        0x001885u, 0x001886u, 10u
    },
    {
        0x0018A9u, 0x0018A9u, 10u
    },
    {
        0x001920u, 0x00192Bu, 10u
    },
    {
        0x001930u, 0x00193Bu, 10u
    },
    {
        0x001944u, 0x001945u, 15u
    },
    {
        0x001946u, 0x00194Fu, 31u
    },
    {
        0x0019D0u, 0x0019DAu, 31u
    },
    {
        0x001A17u, 0x001A1Bu, 10u
    },
    {
        0x001A55u, 0x001A5Eu, 10u
    },
    {
        0x001A60u, 0x001A7Cu, 10u
    },
    {
        0x001A7Fu, 0x001A7Fu, 10u
    },
    {
        0x001A80u, 0x001A89u, 31u
    },
    {
        0x001A90u, 0x001A99u, 31u
    },
    {
        0x001AB0u, 0x001ADDu, 10u
    },
    {
        0x001AE0u, 0x001AEAu, 10u
    },
    {
        0x001AEBu, 0x001AEBu, 16u
    },
    {
        0x001B00u, 0x001B04u, 10u
    },
    {
        0x001B05u, 0x001B33u, 1u
    },
    {
        0x001B34u, 0x001B43u, 10u
    },
    {
        0x001B44u, 0x001B44u, 40u
    },
    {
        0x001B45u, 0x001B4Cu, 1u
    },
    {
        0x001B4Eu, 0x001B4Fu, 5u
    },
    {
        0x001B50u, 0x001B59u, 3u
    },
    {
        0x001B5Au, 0x001B5Bu, 5u
    },
    {
        0x001B5Cu, 0x001B5Cu, 22u
    },
    {
        0x001B5Du, 0x001B60u, 5u
    },
    {
        0x001B61u, 0x001B6Au, 22u
    },
    {
        0x001B6Bu, 0x001B73u, 10u
    },
    {
        0x001B74u, 0x001B7Cu, 22u
    },
    {
        0x001B7Du, 0x001B7Fu, 5u
    },
    {
        0x001B80u, 0x001B82u, 10u
    },
    {
        0x001BA1u, 0x001BADu, 10u
    },
    {
        0x001BB0u, 0x001BB9u, 31u
    },
    {
        0x001BC0u, 0x001BE5u, 3u
    },
    {
        0x001BE6u, 0x001BF1u, 10u
    },
    {
        0x001BF2u, 0x001BF3u, 39u
    },
    {
        0x001C24u, 0x001C37u, 10u
    },
    {
        0x001C3Bu, 0x001C3Fu, 5u
    },
    {
        0x001C40u, 0x001C49u, 31u
    },
    {
        0x001C50u, 0x001C59u, 31u
    },
    {
        0x001C7Eu, 0x001C7Fu, 5u
    },
    {
        0x001CD0u, 0x001CD2u, 10u
    },
    {
        0x001CD4u, 0x001CE8u, 10u
    },
    {
        0x001CEDu, 0x001CEDu, 10u
    },
    {
        0x001CF4u, 0x001CF4u, 10u
    },
    {
        0x001CF7u, 0x001CF9u, 10u
    },
    {
        0x001DC0u, 0x001DCCu, 10u
    },
    {
        0x001DCDu, 0x001DCDu, 16u
    },
    {
        0x001DCEu, 0x001DFBu, 10u
    },
    {
        0x001DFCu, 0x001DFCu, 16u
    },
    {
        0x001DFDu, 0x001DFFu, 10u
    },
    {
        0x001FFDu, 0x001FFDu, 6u
    },
    {
        0x002000u, 0x002006u, 5u
    },
    {
        0x002007u, 0x002007u, 16u
    },
    {
        0x002008u, 0x00200Au, 5u
    },
    {
        0x00200Bu, 0x00200Bu, 42u
    },
    {
        0x00200Cu, 0x00200Cu, 10u
    },
    {
        0x00200Du, 0x00200Du, 43u
    },
    {
        0x00200Eu, 0x00200Fu, 10u
    },
    {
        0x002010u, 0x002010u, 19u
    },
    {
        0x002011u, 0x002011u, 16u
    },
    {
        0x002012u, 0x002013u, 19u
    },
    {
        0x002014u, 0x002014u, 4u
    },
    {
        0x002018u, 0x002018u, 163u
    },
    {
        0x002019u, 0x002019u, 291u
    },
    {
        0x00201Au, 0x00201Au, 32u
    },
    {
        0x00201Bu, 0x00201Cu, 163u
    },
    {
        0x00201Du, 0x00201Du, 291u
    },
    {
        0x00201Eu, 0x00201Eu, 32u
    },
    {
        0x00201Fu, 0x00201Fu, 163u
    },
    {
        0x002024u, 0x002026u, 23u
    },
    {
        0x002027u, 0x002027u, 5u
    },
    {
        0x002028u, 0x002029u, 7u
    },
    {
        0x00202Au, 0x00202Eu, 10u
    },
    {
        0x00202Fu, 0x00202Fu, 16u
    },
    {
        0x002030u, 0x002037u, 33u
    },
    {
        0x002039u, 0x002039u, 163u
    },
    {
        0x00203Au, 0x00203Au, 291u
    },
    {
        0x00203Cu, 0x00203Du, 30u
    },
    {
        0x002044u, 0x002044u, 24u
    },
    {
        0x002045u, 0x002045u, 32u
    },
    {
        0x002046u, 0x002046u, 9u
    },
    {
        0x002047u, 0x002049u, 30u
    },
    {
        0x002056u, 0x002056u, 5u
    },
    {
        0x002057u, 0x002057u, 33u
    },
    {
        0x002058u, 0x00205Bu, 5u
    },
    {
        0x00205Du, 0x00205Fu, 5u
    },
    {
        0x002060u, 0x002060u, 41u
    },
    {
        0x002066u, 0x00206Fu, 10u
    },
    {
        0x00207Du, 0x00207Du, 32u
    },
    {
        0x00207Eu, 0x00207Eu, 9u
    },
    {
        0x00208Du, 0x00208Du, 32u
    },
    {
        0x00208Eu, 0x00208Eu, 9u
    },
    {
        0x0020A0u, 0x0020A6u, 34u
    },
    {
        0x0020A7u, 0x0020A7u, 33u
    },
    {
        0x0020A8u, 0x0020A8u, 34u
    },
    {
        0x0020A9u, 0x0020A9u, 98u
    },
    {
        0x0020AAu, 0x0020B5u, 34u
    },
    {
        0x0020B6u, 0x0020B6u, 33u
    },
    {
        0x0020B7u, 0x0020BAu, 34u
    },
    {
        0x0020BBu, 0x0020BBu, 33u
    },
    {
        0x0020BCu, 0x0020BDu, 34u
    },
    {
        0x0020BEu, 0x0020BEu, 33u
    },
    {
        0x0020BFu, 0x0020BFu, 34u
    },
    {
        0x0020C0u, 0x0020C0u, 33u
    },
    {
        0x0020C1u, 0x0020CFu, 34u
    },
    {
        0x0020D0u, 0x0020F0u, 10u
    },
    {
        0x002103u, 0x002103u, 33u
    },
    {
        0x002109u, 0x002109u, 33u
    },
    {
        0x002116u, 0x002116u, 34u
    },
    {
        0x002212u, 0x002213u, 34u
    },
    {
        0x0022EFu, 0x0022EFu, 23u
    },
    {
        0x002308u, 0x002308u, 32u
    },
    {
        0x002309u, 0x002309u, 9u
    },
    {
        0x00230Au, 0x00230Au, 32u
    },
    {
        0x00230Bu, 0x00230Bu, 9u
    },
    {
        0x00231Au, 0x00231Bu, 86u
    },
    {
        0x002329u, 0x002329u, 96u
    },
    {
        0x00232Au, 0x00232Au, 73u
    },
    {
        0x0023E9u, 0x0023ECu, 64u
    },
    {
        0x0023F0u, 0x0023F0u, 86u
    },
    {
        0x0023F1u, 0x0023F2u, 22u
    },
    {
        0x0023F3u, 0x0023F3u, 86u
    },
    {
        0x0025CCu, 0x0025CCu, 1024u
    },
    {
        0x0025FDu, 0x0025FEu, 64u
    },
    {
        0x002600u, 0x002603u, 22u
    },
    {
        0x002614u, 0x002615u, 86u
    },
    {
        0x002618u, 0x002618u, 22u
    },
    {
        0x00261Au, 0x00261Cu, 22u
    },
    {
        0x00261Du, 0x00261Du, 13u
    },
    {
        0x00261Eu, 0x00261Fu, 22u
    },
    {
        0x002630u, 0x002637u, 64u
    },
    {
        0x002639u, 0x00263Bu, 22u
    },
    {
        0x002648u, 0x002653u, 64u
    },
    {
        0x002668u, 0x002668u, 22u
    },
    {
        0x00267Fu, 0x00267Fu, 86u
    },
    {
        0x00268Au, 0x00268Fu, 64u
    },
    {
        0x002693u, 0x002693u, 64u
    },
    {
        0x0026A1u, 0x0026A1u, 64u
    },
    {
        0x0026AAu, 0x0026ABu, 64u
    },
    {
        0x0026BDu, 0x0026BEu, 86u
    },
    {
        0x0026BFu, 0x0026C3u, 22u
    },
    {
        0x0026C4u, 0x0026C5u, 86u
    },
    {
        0x0026C6u, 0x0026C8u, 22u
    },
    {
        0x0026CDu, 0x0026CDu, 22u
    },
    {
        0x0026CEu, 0x0026CEu, 64u
    },
    {
        0x0026CFu, 0x0026D1u, 22u
    },
    {
        0x0026D3u, 0x0026D3u, 22u
    },
    {
        0x0026D4u, 0x0026D4u, 86u
    },
    {
        0x0026D8u, 0x0026D9u, 22u
    },
    {
        0x0026DCu, 0x0026DCu, 22u
    },
    {
        0x0026DFu, 0x0026E1u, 22u
    },
    {
        0x0026EAu, 0x0026EAu, 86u
    },
    {
        0x0026F1u, 0x0026F1u, 22u
    },
    {
        0x0026F2u, 0x0026F3u, 86u
    },
    {
        0x0026F4u, 0x0026F4u, 22u
    },
    {
        0x0026F5u, 0x0026F5u, 86u
    },
    {
        0x0026F7u, 0x0026F8u, 22u
    },
    {
        0x0026F9u, 0x0026F9u, 13u
    },
    {
        0x0026FAu, 0x0026FAu, 86u
    },
    {
        0x0026FDu, 0x0026FDu, 86u
    },
    {
        0x0026FEu, 0x002704u, 22u
    },
    {
        0x002705u, 0x002705u, 64u
    },
    {
        0x002708u, 0x002709u, 22u
    },
    {
        0x00270Au, 0x00270Bu, 77u
    },
    {
        0x00270Cu, 0x00270Du, 13u
    },
    {
        0x002728u, 0x002728u, 64u
    },
    {
        0x00274Cu, 0x00274Cu, 64u
    },
    {
        0x00274Eu, 0x00274Eu, 64u
    },
    {
        0x002753u, 0x002755u, 64u
    },
    {
        0x002757u, 0x002757u, 64u
    },
    {
        0x00275Bu, 0x002760u, 35u
    },
    {
        0x002762u, 0x002763u, 15u
    },
    {
        0x002764u, 0x002764u, 22u
    },
    {
        0x002768u, 0x002768u, 32u
    },
    {
        0x002769u, 0x002769u, 9u
    },
    {
        0x00276Au, 0x00276Au, 32u
    },
    {
        0x00276Bu, 0x00276Bu, 9u
    },
    {
        0x00276Cu, 0x00276Cu, 32u
    },
    {
        0x00276Du, 0x00276Du, 9u
    },
    {
        0x00276Eu, 0x00276Eu, 32u
    },
    {
        0x00276Fu, 0x00276Fu, 9u
    },
    {
        0x002770u, 0x002770u, 32u
    },
    {
        0x002771u, 0x002771u, 9u
    },
    {
        0x002772u, 0x002772u, 32u
    },
    {
        0x002773u, 0x002773u, 9u
    },
    {
        0x002774u, 0x002774u, 32u
    },
    {
        0x002775u, 0x002775u, 9u
    },
    {
        0x002795u, 0x002797u, 64u
    },
    {
        0x0027B0u, 0x0027B0u, 64u
    },
    {
        0x0027BFu, 0x0027BFu, 64u
    },
    {
        0x0027C5u, 0x0027C5u, 32u
    },
    {
        0x0027C6u, 0x0027C6u, 9u
    },
    {
        0x0027E6u, 0x0027E6u, 32u
    },
    {
        0x0027E7u, 0x0027E7u, 9u
    },
    {
        0x0027E8u, 0x0027E8u, 32u
    },
    {
        0x0027E9u, 0x0027E9u, 9u
    },
    {
        0x0027EAu, 0x0027EAu, 32u
    },
    {
        0x0027EBu, 0x0027EBu, 9u
    },
    {
        0x0027ECu, 0x0027ECu, 32u
    },
    {
        0x0027EDu, 0x0027EDu, 9u
    },
    {
        0x0027EEu, 0x0027EEu, 32u
    },
    {
        0x0027EFu, 0x0027EFu, 9u
    },
    {
        0x002800u, 0x002800u, 5u
    },
    {
        0x002983u, 0x002983u, 32u
    },
    {
        0x002984u, 0x002984u, 9u
    },
    {
        0x002985u, 0x002985u, 32u
    },
    {
        0x002986u, 0x002986u, 9u
    },
    {
        0x002987u, 0x002987u, 32u
    },
    {
        0x002988u, 0x002988u, 9u
    },
    {
        0x002989u, 0x002989u, 32u
    },
    {
        0x00298Au, 0x00298Au, 9u
    },
    {
        0x00298Bu, 0x00298Bu, 32u
    },
    {
        0x00298Cu, 0x00298Cu, 9u
    },
    {
        0x00298Du, 0x00298Du, 32u
    },
    {
        0x00298Eu, 0x00298Eu, 9u
    },
    {
        0x00298Fu, 0x00298Fu, 32u
    },
    {
        0x002990u, 0x002990u, 9u
    },
    {
        0x002991u, 0x002991u, 32u
    },
    {
        0x002992u, 0x002992u, 9u
    },
    {
        0x002993u, 0x002993u, 32u
    },
    {
        0x002994u, 0x002994u, 9u
    },
    {
        0x002995u, 0x002995u, 32u
    },
    {
        0x002996u, 0x002996u, 9u
    },
    {
        0x002997u, 0x002997u, 32u
    },
    {
        0x002998u, 0x002998u, 9u
    },
    {
        0x0029D8u, 0x0029D8u, 32u
    },
    {
        0x0029D9u, 0x0029D9u, 9u
    },
    {
        0x0029DAu, 0x0029DAu, 32u
    },
    {
        0x0029DBu, 0x0029DBu, 9u
    },
    {
        0x0029FCu, 0x0029FCu, 32u
    },
    {
        0x0029FDu, 0x0029FDu, 9u
    },
    {
        0x002B1Bu, 0x002B1Cu, 64u
    },
    {
        0x002B50u, 0x002B50u, 64u
    },
    {
        0x002B55u, 0x002B55u, 64u
    },
    {
        0x002CEFu, 0x002CF1u, 10u
    },
    {
        0x002CF9u, 0x002CF9u, 15u
    },
    {
        0x002CFAu, 0x002CFCu, 5u
    },
    {
        0x002CFEu, 0x002CFEu, 15u
    },
    {
        0x002CFFu, 0x002CFFu, 5u
    },
    {
        0x002D70u, 0x002D70u, 5u
    },
    {
        0x002D7Fu, 0x002D7Fu, 10u
    },
    {
        0x002DE0u, 0x002DFFu, 10u
    },
    {
        0x002E00u, 0x002E01u, 35u
    },
    {
        0x002E02u, 0x002E02u, 163u
    },
    {
        0x002E03u, 0x002E03u, 291u
    },
    {
        0x002E04u, 0x002E04u, 163u
    },
    {
        0x002E05u, 0x002E05u, 291u
    },
    {
        0x002E06u, 0x002E08u, 35u
    },
    {
        0x002E09u, 0x002E09u, 163u
    },
    {
        0x002E0Au, 0x002E0Au, 291u
    },
    {
        0x002E0Bu, 0x002E0Bu, 35u
    },
    {
        0x002E0Cu, 0x002E0Cu, 163u
    },
    {
        0x002E0Du, 0x002E0Du, 291u
    },
    {
        0x002E0Eu, 0x002E15u, 5u
    },
    {
        0x002E17u, 0x002E17u, 19u
    },
    {
        0x002E18u, 0x002E18u, 32u
    },
    {
        0x002E19u, 0x002E19u, 5u
    },
    {
        0x002E1Cu, 0x002E1Cu, 163u
    },
    {
        0x002E1Du, 0x002E1Du, 291u
    },
    {
        0x002E20u, 0x002E20u, 163u
    },
    {
        0x002E21u, 0x002E21u, 291u
    },
    {
        0x002E22u, 0x002E22u, 32u
    },
    {
        0x002E23u, 0x002E23u, 9u
    },
    {
        0x002E24u, 0x002E24u, 32u
    },
    {
        0x002E25u, 0x002E25u, 9u
    },
    {
        0x002E26u, 0x002E26u, 32u
    },
    {
        0x002E27u, 0x002E27u, 9u
    },
    {
        0x002E28u, 0x002E28u, 32u
    },
    {
        0x002E29u, 0x002E29u, 9u
    },
    {
        0x002E2Au, 0x002E2Du, 5u
    },
    {
        0x002E2Eu, 0x002E2Eu, 15u
    },
    {
        0x002E30u, 0x002E31u, 5u
    },
    {
        0x002E33u, 0x002E34u, 5u
    },
    {
        0x002E3Au, 0x002E3Bu, 4u
    },
    {
        0x002E3Cu, 0x002E3Eu, 5u
    },
    {
        0x002E40u, 0x002E40u, 19u
    },
    {
        0x002E41u, 0x002E41u, 5u
    },
    {
        0x002E42u, 0x002E42u, 32u
    },
    {
        0x002E43u, 0x002E4Au, 5u
    },
    {
        0x002E4Cu, 0x002E4Cu, 5u
    },
    {
        0x002E4Eu, 0x002E4Fu, 5u
    },
    {
        0x002E53u, 0x002E54u, 15u
    },
    {
        0x002E55u, 0x002E55u, 32u
    },
    {
        0x002E56u, 0x002E56u, 11u
    },
    {
        0x002E57u, 0x002E57u, 32u
    },
    {
        0x002E58u, 0x002E58u, 11u
    },
    {
        0x002E59u, 0x002E59u, 32u
    },
    {
        0x002E5Au, 0x002E5Au, 11u
    },
    {
        0x002E5Bu, 0x002E5Bu, 32u
    },
    {
        0x002E5Cu, 0x002E5Cu, 11u
    },
    {
        0x002E5Du, 0x002E5Du, 19u
    },
    {
        0x002E80u, 0x002E99u, 86u
    },
    {
        0x002E9Bu, 0x002EF3u, 86u
    },
    {
        0x002F00u, 0x002FD5u, 86u
    },
    {
        0x002FF0u, 0x002FFFu, 86u
    },
    {
        0x003000u, 0x003000u, 69u
    },
    {
        0x003001u, 0x003002u, 73u
    },
    {
        0x003003u, 0x003004u, 86u
    },
    {
        0x003005u, 0x003005u, 94u
    },
    {
        0x003006u, 0x003007u, 86u
    },
    {
        0x003008u, 0x003008u, 96u
    },
    {
        0x003009u, 0x003009u, 73u
    },
    {
        0x00300Au, 0x00300Au, 96u
    },
    {
        0x00300Bu, 0x00300Bu, 73u
    },
    {
        0x00300Cu, 0x00300Cu, 96u
    },
    {
        0x00300Du, 0x00300Du, 73u
    },
    {
        0x00300Eu, 0x00300Eu, 96u
    },
    {
        0x00300Fu, 0x00300Fu, 73u
    },
    {
        0x003010u, 0x003010u, 96u
    },
    {
        0x003011u, 0x003011u, 73u
    },
    {
        0x003012u, 0x003013u, 86u
    },
    {
        0x003014u, 0x003014u, 96u
    },
    {
        0x003015u, 0x003015u, 73u
    },
    {
        0x003016u, 0x003016u, 96u
    },
    {
        0x003017u, 0x003017u, 73u
    },
    {
        0x003018u, 0x003018u, 96u
    },
    {
        0x003019u, 0x003019u, 73u
    },
    {
        0x00301Au, 0x00301Au, 96u
    },
    {
        0x00301Bu, 0x00301Bu, 73u
    },
    {
        0x00301Cu, 0x00301Cu, 94u
    },
    {
        0x00301Du, 0x00301Du, 96u
    },
    {
        0x00301Eu, 0x00301Fu, 73u
    },
    {
        0x003020u, 0x003029u, 86u
    },
    {
        0x00302Au, 0x00302Fu, 74u
    },
    {
        0x003030u, 0x003034u, 86u
    },
    {
        0x003035u, 0x003035u, 74u
    },
    {
        0x003036u, 0x00303Au, 86u
    },
    {
        0x00303Bu, 0x00303Cu, 94u
    },
    {
        0x00303Du, 0x00303Eu, 86u
    },
    {
        0x00303Fu, 0x00303Fu, 22u
    },
    {
        0x003041u, 0x003041u, 94u
    },
    {
        0x003042u, 0x003042u, 86u
    },
    {
        0x003043u, 0x003043u, 94u
    },
    {
        0x003044u, 0x003044u, 86u
    },
    {
        0x003045u, 0x003045u, 94u
    },
    {
        0x003046u, 0x003046u, 86u
    },
    {
        0x003047u, 0x003047u, 94u
    },
    {
        0x003048u, 0x003048u, 86u
    },
    {
        0x003049u, 0x003049u, 94u
    },
    {
        0x00304Au, 0x003062u, 86u
    },
    {
        0x003063u, 0x003063u, 94u
    },
    {
        0x003064u, 0x003082u, 86u
    },
    {
        0x003083u, 0x003083u, 94u
    },
    {
        0x003084u, 0x003084u, 86u
    },
    {
        0x003085u, 0x003085u, 94u
    },
    {
        0x003086u, 0x003086u, 86u
    },
    {
        0x003087u, 0x003087u, 94u
    },
    {
        0x003088u, 0x00308Du, 86u
    },
    {
        0x00308Eu, 0x00308Eu, 94u
    },
    {
        0x00308Fu, 0x003094u, 86u
    },
    {
        0x003095u, 0x003096u, 94u
    },
    {
        0x003099u, 0x00309Au, 74u
    },
    {
        0x00309Bu, 0x00309Eu, 94u
    },
    {
        0x00309Fu, 0x00309Fu, 86u
    },
    {
        0x0030A0u, 0x0030A1u, 94u
    },
    {
        0x0030A2u, 0x0030A2u, 86u
    },
    {
        0x0030A3u, 0x0030A3u, 94u
    },
    {
        0x0030A4u, 0x0030A4u, 86u
    },
    {
        0x0030A5u, 0x0030A5u, 94u
    },
    {
        0x0030A6u, 0x0030A6u, 86u
    },
    {
        0x0030A7u, 0x0030A7u, 94u
    },
    {
        0x0030A8u, 0x0030A8u, 86u
    },
    {
        0x0030A9u, 0x0030A9u, 94u
    },
    {
        0x0030AAu, 0x0030C2u, 86u
    },
    {
        0x0030C3u, 0x0030C3u, 94u
    },
    {
        0x0030C4u, 0x0030E2u, 86u
    },
    {
        0x0030E3u, 0x0030E3u, 94u
    },
    {
        0x0030E4u, 0x0030E4u, 86u
    },
    {
        0x0030E5u, 0x0030E5u, 94u
    },
    {
        0x0030E6u, 0x0030E6u, 86u
    },
    {
        0x0030E7u, 0x0030E7u, 94u
    },
    {
        0x0030E8u, 0x0030EDu, 86u
    },
    {
        0x0030EEu, 0x0030EEu, 94u
    },
    {
        0x0030EFu, 0x0030F4u, 86u
    },
    {
        0x0030F5u, 0x0030F6u, 94u
    },
    {
        0x0030F7u, 0x0030FAu, 86u
    },
    {
        0x0030FBu, 0x0030FEu, 94u
    },
    {
        0x0030FFu, 0x0030FFu, 86u
    },
    {
        0x003105u, 0x00312Fu, 86u
    },
    {
        0x003131u, 0x00318Eu, 86u
    },
    {
        0x003190u, 0x0031E5u, 86u
    },
    {
        0x0031EFu, 0x0031EFu, 86u
    },
    {
        0x0031F0u, 0x0031FFu, 94u
    },
    {
        0x003200u, 0x00321Eu, 86u
    },
    {
        0x003220u, 0x003247u, 86u
    },
    {
        0x003250u, 0x004DBFu, 86u
    },
    {
        0x004DC0u, 0x004DFFu, 64u
    },
    {
        0x004E00u, 0x00A014u, 86u
    },
    {
        0x00A015u, 0x00A015u, 94u
    },
    {
        0x00A016u, 0x00A48Cu, 86u
    },
    {
        0x00A490u, 0x00A4C6u, 86u
    },
    {
        0x00A4FEu, 0x00A4FFu, 5u
    },
    {
        0x00A60Du, 0x00A60Du, 5u
    },
    {
        0x00A60Eu, 0x00A60Eu, 15u
    },
    {
        0x00A60Fu, 0x00A60Fu, 5u
    },
    {
        0x00A620u, 0x00A629u, 31u
    },
    {
        0x00A66Fu, 0x00A672u, 10u
    },
    {
        0x00A674u, 0x00A67Du, 10u
    },
    {
        0x00A69Eu, 0x00A69Fu, 10u
    },
    {
        0x00A6F0u, 0x00A6F1u, 10u
    },
    {
        0x00A6F3u, 0x00A6F7u, 5u
    },
    {
        0x00A802u, 0x00A802u, 10u
    },
    {
        0x00A806u, 0x00A806u, 10u
    },
    {
        0x00A80Bu, 0x00A80Bu, 10u
    },
    {
        0x00A823u, 0x00A827u, 10u
    },
    {
        0x00A82Cu, 0x00A82Cu, 10u
    },
    {
        0x00A838u, 0x00A838u, 33u
    },
    {
        0x00A874u, 0x00A875u, 6u
    },
    {
        0x00A876u, 0x00A877u, 15u
    },
    {
        0x00A880u, 0x00A881u, 10u
    },
    {
        0x00A8B4u, 0x00A8C5u, 10u
    },
    {
        0x00A8CEu, 0x00A8CFu, 5u
    },
    {
        0x00A8D0u, 0x00A8D9u, 31u
    },
    {
        0x00A8E0u, 0x00A8F1u, 10u
    },
    {
        0x00A8FCu, 0x00A8FCu, 6u
    },
    {
        0x00A8FFu, 0x00A8FFu, 10u
    },
    {
        0x00A900u, 0x00A909u, 31u
    },
    {
        0x00A926u, 0x00A92Du, 10u
    },
    {
        0x00A92Eu, 0x00A92Fu, 5u
    },
    {
        0x00A947u, 0x00A953u, 10u
    },
    {
        0x00A960u, 0x00A97Cu, 89u
    },
    {
        0x00A980u, 0x00A983u, 10u
    },
    {
        0x00A984u, 0x00A9B2u, 1u
    },
    {
        0x00A9B3u, 0x00A9BFu, 10u
    },
    {
        0x00A9C0u, 0x00A9C0u, 40u
    },
    {
        0x00A9C1u, 0x00A9C6u, 22u
    },
    {
        0x00A9C7u, 0x00A9C9u, 5u
    },
    {
        0x00A9CAu, 0x00A9CDu, 22u
    },
    {
        0x00A9CFu, 0x00A9CFu, 5u
    },
    {
        0x00A9D0u, 0x00A9D9u, 3u
    },
    {
        0x00A9DEu, 0x00A9DFu, 22u
    },
    {
        0x00A9E5u, 0x00A9E5u, 10u
    },
    {
        0x00A9F0u, 0x00A9F9u, 31u
    },
    {
        0x00AA00u, 0x00AA28u, 3u
    },
    {
        0x00AA29u, 0x00AA36u, 10u
    },
    {
        0x00AA40u, 0x00AA42u, 5u
    },
    {
        0x00AA43u, 0x00AA43u, 10u
    },
    {
        0x00AA44u, 0x00AA4Bu, 5u
    },
    {
        0x00AA4Cu, 0x00AA4Du, 10u
    },
    {
        0x00AA50u, 0x00AA59u, 3u
    },
    {
        0x00AA5Cu, 0x00AA5Cu, 22u
    },
    {
        0x00AA5Du, 0x00AA5Fu, 5u
    },
    {
        0x00AA7Bu, 0x00AA7Du, 10u
    },
    {
        0x00AAB0u, 0x00AAB0u, 10u
    },
    {
        0x00AAB2u, 0x00AAB4u, 10u
    },
    {
        0x00AAB7u, 0x00AAB8u, 10u
    },
    {
        0x00AABEu, 0x00AABFu, 10u
    },
    {
        0x00AAC1u, 0x00AAC1u, 10u
    },
    {
        0x00AAEBu, 0x00AAEFu, 10u
    },
    {
        0x00AAF0u, 0x00AAF1u, 5u
    },
    {
        0x00AAF5u, 0x00AAF6u, 10u
    },
    {
        0x00ABE3u, 0x00ABEAu, 10u
    },
    {
        0x00ABEBu, 0x00ABEBu, 5u
    },
    {
        0x00ABECu, 0x00ABEDu, 10u
    },
    {
        0x00ABF0u, 0x00ABF9u, 31u
    },
    {
        0x00AC00u, 0x00AC00u, 81u
    },
    {
        0x00AC01u, 0x00AC1Bu, 82u
    },
    {
        0x00AC1Cu, 0x00AC1Cu, 81u
    },
    {
        0x00AC1Du, 0x00AC37u, 82u
    },
    {
        0x00AC38u, 0x00AC38u, 81u
    },
    {
        0x00AC39u, 0x00AC53u, 82u
    },
    {
        0x00AC54u, 0x00AC54u, 81u
    },
    {
        0x00AC55u, 0x00AC6Fu, 82u
    },
    {
        0x00AC70u, 0x00AC70u, 81u
    },
    {
        0x00AC71u, 0x00AC8Bu, 82u
    },
    {
        0x00AC8Cu, 0x00AC8Cu, 81u
    },
    {
        0x00AC8Du, 0x00ACA7u, 82u
    },
    {
        0x00ACA8u, 0x00ACA8u, 81u
    },
    {
        0x00ACA9u, 0x00ACC3u, 82u
    },
    {
        0x00ACC4u, 0x00ACC4u, 81u
    },
    {
        0x00ACC5u, 0x00ACDFu, 82u
    },
    {
        0x00ACE0u, 0x00ACE0u, 81u
    },
    {
        0x00ACE1u, 0x00ACFBu, 82u
    },
    {
        0x00ACFCu, 0x00ACFCu, 81u
    },
    {
        0x00ACFDu, 0x00AD17u, 82u
    },
    {
        0x00AD18u, 0x00AD18u, 81u
    },
    {
        0x00AD19u, 0x00AD33u, 82u
    },
    {
        0x00AD34u, 0x00AD34u, 81u
    },
    {
        0x00AD35u, 0x00AD4Fu, 82u
    },
    {
        0x00AD50u, 0x00AD50u, 81u
    },
    {
        0x00AD51u, 0x00AD6Bu, 82u
    },
    {
        0x00AD6Cu, 0x00AD6Cu, 81u
    },
    {
        0x00AD6Du, 0x00AD87u, 82u
    },
    {
        0x00AD88u, 0x00AD88u, 81u
    },
    {
        0x00AD89u, 0x00ADA3u, 82u
    },
    {
        0x00ADA4u, 0x00ADA4u, 81u
    },
    {
        0x00ADA5u, 0x00ADBFu, 82u
    },
    {
        0x00ADC0u, 0x00ADC0u, 81u
    },
    {
        0x00ADC1u, 0x00ADDBu, 82u
    },
    {
        0x00ADDCu, 0x00ADDCu, 81u
    },
    {
        0x00ADDDu, 0x00ADF7u, 82u
    },
    {
        0x00ADF8u, 0x00ADF8u, 81u
    },
    {
        0x00ADF9u, 0x00AE13u, 82u
    },
    {
        0x00AE14u, 0x00AE14u, 81u
    },
    {
        0x00AE15u, 0x00AE2Fu, 82u
    },
    {
        0x00AE30u, 0x00AE30u, 81u
    },
    {
        0x00AE31u, 0x00AE4Bu, 82u
    },
    {
        0x00AE4Cu, 0x00AE4Cu, 81u
    },
    {
        0x00AE4Du, 0x00AE67u, 82u
    },
    {
        0x00AE68u, 0x00AE68u, 81u
    },
    {
        0x00AE69u, 0x00AE83u, 82u
    },
    {
        0x00AE84u, 0x00AE84u, 81u
    },
    {
        0x00AE85u, 0x00AE9Fu, 82u
    },
    {
        0x00AEA0u, 0x00AEA0u, 81u
    },
    {
        0x00AEA1u, 0x00AEBBu, 82u
    },
    {
        0x00AEBCu, 0x00AEBCu, 81u
    },
    {
        0x00AEBDu, 0x00AED7u, 82u
    },
    {
        0x00AED8u, 0x00AED8u, 81u
    },
    {
        0x00AED9u, 0x00AEF3u, 82u
    },
    {
        0x00AEF4u, 0x00AEF4u, 81u
    },
    {
        0x00AEF5u, 0x00AF0Fu, 82u
    },
    {
        0x00AF10u, 0x00AF10u, 81u
    },
    {
        0x00AF11u, 0x00AF2Bu, 82u
    },
    {
        0x00AF2Cu, 0x00AF2Cu, 81u
    },
    {
        0x00AF2Du, 0x00AF47u, 82u
    },
    {
        0x00AF48u, 0x00AF48u, 81u
    },
    {
        0x00AF49u, 0x00AF63u, 82u
    },
    {
        0x00AF64u, 0x00AF64u, 81u
    },
    {
        0x00AF65u, 0x00AF7Fu, 82u
    },
    {
        0x00AF80u, 0x00AF80u, 81u
    },
    {
        0x00AF81u, 0x00AF9Bu, 82u
    },
    {
        0x00AF9Cu, 0x00AF9Cu, 81u
    },
    {
        0x00AF9Du, 0x00AFB7u, 82u
    },
    {
        0x00AFB8u, 0x00AFB8u, 81u
    },
    {
        0x00AFB9u, 0x00AFD3u, 82u
    },
    {
        0x00AFD4u, 0x00AFD4u, 81u
    },
    {
        0x00AFD5u, 0x00AFEFu, 82u
    },
    {
        0x00AFF0u, 0x00AFF0u, 81u
    },
    {
        0x00AFF1u, 0x00B00Bu, 82u
    },
    {
        0x00B00Cu, 0x00B00Cu, 81u
    },
    {
        0x00B00Du, 0x00B027u, 82u
    },
    {
        0x00B028u, 0x00B028u, 81u
    },
    {
        0x00B029u, 0x00B043u, 82u
    },
    {
        0x00B044u, 0x00B044u, 81u
    },
    {
        0x00B045u, 0x00B05Fu, 82u
    },
    {
        0x00B060u, 0x00B060u, 81u
    },
    {
        0x00B061u, 0x00B07Bu, 82u
    },
    {
        0x00B07Cu, 0x00B07Cu, 81u
    },
    {
        0x00B07Du, 0x00B097u, 82u
    },
    {
        0x00B098u, 0x00B098u, 81u
    },
    {
        0x00B099u, 0x00B0B3u, 82u
    },
    {
        0x00B0B4u, 0x00B0B4u, 81u
    },
    {
        0x00B0B5u, 0x00B0CFu, 82u
    },
    {
        0x00B0D0u, 0x00B0D0u, 81u
    },
    {
        0x00B0D1u, 0x00B0EBu, 82u
    },
    {
        0x00B0ECu, 0x00B0ECu, 81u
    },
    {
        0x00B0EDu, 0x00B107u, 82u
    },
    {
        0x00B108u, 0x00B108u, 81u
    },
    {
        0x00B109u, 0x00B123u, 82u
    },
    {
        0x00B124u, 0x00B124u, 81u
    },
    {
        0x00B125u, 0x00B13Fu, 82u
    },
    {
        0x00B140u, 0x00B140u, 81u
    },
    {
        0x00B141u, 0x00B15Bu, 82u
    },
    {
        0x00B15Cu, 0x00B15Cu, 81u
    },
    {
        0x00B15Du, 0x00B177u, 82u
    },
    {
        0x00B178u, 0x00B178u, 81u
    },
    {
        0x00B179u, 0x00B193u, 82u
    },
    {
        0x00B194u, 0x00B194u, 81u
    },
    {
        0x00B195u, 0x00B1AFu, 82u
    },
    {
        0x00B1B0u, 0x00B1B0u, 81u
    },
    {
        0x00B1B1u, 0x00B1CBu, 82u
    },
    {
        0x00B1CCu, 0x00B1CCu, 81u
    },
    {
        0x00B1CDu, 0x00B1E7u, 82u
    },
    {
        0x00B1E8u, 0x00B1E8u, 81u
    },
    {
        0x00B1E9u, 0x00B203u, 82u
    },
    {
        0x00B204u, 0x00B204u, 81u
    },
    {
        0x00B205u, 0x00B21Fu, 82u
    },
    {
        0x00B220u, 0x00B220u, 81u
    },
    {
        0x00B221u, 0x00B23Bu, 82u
    },
    {
        0x00B23Cu, 0x00B23Cu, 81u
    },
    {
        0x00B23Du, 0x00B257u, 82u
    },
    {
        0x00B258u, 0x00B258u, 81u
    },
    {
        0x00B259u, 0x00B273u, 82u
    },
    {
        0x00B274u, 0x00B274u, 81u
    },
    {
        0x00B275u, 0x00B28Fu, 82u
    },
    {
        0x00B290u, 0x00B290u, 81u
    },
    {
        0x00B291u, 0x00B2ABu, 82u
    },
    {
        0x00B2ACu, 0x00B2ACu, 81u
    },
    {
        0x00B2ADu, 0x00B2C7u, 82u
    },
    {
        0x00B2C8u, 0x00B2C8u, 81u
    },
    {
        0x00B2C9u, 0x00B2E3u, 82u
    },
    {
        0x00B2E4u, 0x00B2E4u, 81u
    },
    {
        0x00B2E5u, 0x00B2FFu, 82u
    },
    {
        0x00B300u, 0x00B300u, 81u
    },
    {
        0x00B301u, 0x00B31Bu, 82u
    },
    {
        0x00B31Cu, 0x00B31Cu, 81u
    },
    {
        0x00B31Du, 0x00B337u, 82u
    },
    {
        0x00B338u, 0x00B338u, 81u
    },
    {
        0x00B339u, 0x00B353u, 82u
    },
    {
        0x00B354u, 0x00B354u, 81u
    },
    {
        0x00B355u, 0x00B36Fu, 82u
    },
    {
        0x00B370u, 0x00B370u, 81u
    },
    {
        0x00B371u, 0x00B38Bu, 82u
    },
    {
        0x00B38Cu, 0x00B38Cu, 81u
    },
    {
        0x00B38Du, 0x00B3A7u, 82u
    },
    {
        0x00B3A8u, 0x00B3A8u, 81u
    },
    {
        0x00B3A9u, 0x00B3C3u, 82u
    },
    {
        0x00B3C4u, 0x00B3C4u, 81u
    },
    {
        0x00B3C5u, 0x00B3DFu, 82u
    },
    {
        0x00B3E0u, 0x00B3E0u, 81u
    },
    {
        0x00B3E1u, 0x00B3FBu, 82u
    },
    {
        0x00B3FCu, 0x00B3FCu, 81u
    },
    {
        0x00B3FDu, 0x00B417u, 82u
    },
    {
        0x00B418u, 0x00B418u, 81u
    },
    {
        0x00B419u, 0x00B433u, 82u
    },
    {
        0x00B434u, 0x00B434u, 81u
    },
    {
        0x00B435u, 0x00B44Fu, 82u
    },
    {
        0x00B450u, 0x00B450u, 81u
    },
    {
        0x00B451u, 0x00B46Bu, 82u
    },
    {
        0x00B46Cu, 0x00B46Cu, 81u
    },
    {
        0x00B46Du, 0x00B487u, 82u
    },
    {
        0x00B488u, 0x00B488u, 81u
    },
    {
        0x00B489u, 0x00B4A3u, 82u
    },
    {
        0x00B4A4u, 0x00B4A4u, 81u
    },
    {
        0x00B4A5u, 0x00B4BFu, 82u
    },
    {
        0x00B4C0u, 0x00B4C0u, 81u
    },
    {
        0x00B4C1u, 0x00B4DBu, 82u
    },
    {
        0x00B4DCu, 0x00B4DCu, 81u
    },
    {
        0x00B4DDu, 0x00B4F7u, 82u
    },
    {
        0x00B4F8u, 0x00B4F8u, 81u
    },
    {
        0x00B4F9u, 0x00B513u, 82u
    },
    {
        0x00B514u, 0x00B514u, 81u
    },
    {
        0x00B515u, 0x00B52Fu, 82u
    },
    {
        0x00B530u, 0x00B530u, 81u
    },
    {
        0x00B531u, 0x00B54Bu, 82u
    },
    {
        0x00B54Cu, 0x00B54Cu, 81u
    },
    {
        0x00B54Du, 0x00B567u, 82u
    },
    {
        0x00B568u, 0x00B568u, 81u
    },
    {
        0x00B569u, 0x00B583u, 82u
    },
    {
        0x00B584u, 0x00B584u, 81u
    },
    {
        0x00B585u, 0x00B59Fu, 82u
    },
    {
        0x00B5A0u, 0x00B5A0u, 81u
    },
    {
        0x00B5A1u, 0x00B5BBu, 82u
    },
    {
        0x00B5BCu, 0x00B5BCu, 81u
    },
    {
        0x00B5BDu, 0x00B5D7u, 82u
    },
    {
        0x00B5D8u, 0x00B5D8u, 81u
    },
    {
        0x00B5D9u, 0x00B5F3u, 82u
    },
    {
        0x00B5F4u, 0x00B5F4u, 81u
    },
    {
        0x00B5F5u, 0x00B60Fu, 82u
    },
    {
        0x00B610u, 0x00B610u, 81u
    },
    {
        0x00B611u, 0x00B62Bu, 82u
    },
    {
        0x00B62Cu, 0x00B62Cu, 81u
    },
    {
        0x00B62Du, 0x00B647u, 82u
    },
    {
        0x00B648u, 0x00B648u, 81u
    },
    {
        0x00B649u, 0x00B663u, 82u
    },
    {
        0x00B664u, 0x00B664u, 81u
    },
    {
        0x00B665u, 0x00B67Fu, 82u
    },
    {
        0x00B680u, 0x00B680u, 81u
    },
    {
        0x00B681u, 0x00B69Bu, 82u
    },
    {
        0x00B69Cu, 0x00B69Cu, 81u
    },
    {
        0x00B69Du, 0x00B6B7u, 82u
    },
    {
        0x00B6B8u, 0x00B6B8u, 81u
    },
    {
        0x00B6B9u, 0x00B6D3u, 82u
    },
    {
        0x00B6D4u, 0x00B6D4u, 81u
    },
    {
        0x00B6D5u, 0x00B6EFu, 82u
    },
    {
        0x00B6F0u, 0x00B6F0u, 81u
    },
    {
        0x00B6F1u, 0x00B70Bu, 82u
    },
    {
        0x00B70Cu, 0x00B70Cu, 81u
    },
    {
        0x00B70Du, 0x00B727u, 82u
    },
    {
        0x00B728u, 0x00B728u, 81u
    },
    {
        0x00B729u, 0x00B743u, 82u
    },
    {
        0x00B744u, 0x00B744u, 81u
    },
    {
        0x00B745u, 0x00B75Fu, 82u
    },
    {
        0x00B760u, 0x00B760u, 81u
    },
    {
        0x00B761u, 0x00B77Bu, 82u
    },
    {
        0x00B77Cu, 0x00B77Cu, 81u
    },
    {
        0x00B77Du, 0x00B797u, 82u
    },
    {
        0x00B798u, 0x00B798u, 81u
    },
    {
        0x00B799u, 0x00B7B3u, 82u
    },
    {
        0x00B7B4u, 0x00B7B4u, 81u
    },
    {
        0x00B7B5u, 0x00B7CFu, 82u
    },
    {
        0x00B7D0u, 0x00B7D0u, 81u
    },
    {
        0x00B7D1u, 0x00B7EBu, 82u
    },
    {
        0x00B7ECu, 0x00B7ECu, 81u
    },
    {
        0x00B7EDu, 0x00B807u, 82u
    },
    {
        0x00B808u, 0x00B808u, 81u
    },
    {
        0x00B809u, 0x00B823u, 82u
    },
    {
        0x00B824u, 0x00B824u, 81u
    },
    {
        0x00B825u, 0x00B83Fu, 82u
    },
    {
        0x00B840u, 0x00B840u, 81u
    },
    {
        0x00B841u, 0x00B85Bu, 82u
    },
    {
        0x00B85Cu, 0x00B85Cu, 81u
    },
    {
        0x00B85Du, 0x00B877u, 82u
    },
    {
        0x00B878u, 0x00B878u, 81u
    },
    {
        0x00B879u, 0x00B893u, 82u
    },
    {
        0x00B894u, 0x00B894u, 81u
    },
    {
        0x00B895u, 0x00B8AFu, 82u
    },
    {
        0x00B8B0u, 0x00B8B0u, 81u
    },
    {
        0x00B8B1u, 0x00B8CBu, 82u
    },
    {
        0x00B8CCu, 0x00B8CCu, 81u
    },
    {
        0x00B8CDu, 0x00B8E7u, 82u
    },
    {
        0x00B8E8u, 0x00B8E8u, 81u
    },
    {
        0x00B8E9u, 0x00B903u, 82u
    },
    {
        0x00B904u, 0x00B904u, 81u
    },
    {
        0x00B905u, 0x00B91Fu, 82u
    },
    {
        0x00B920u, 0x00B920u, 81u
    },
    {
        0x00B921u, 0x00B93Bu, 82u
    },
    {
        0x00B93Cu, 0x00B93Cu, 81u
    },
    {
        0x00B93Du, 0x00B957u, 82u
    },
    {
        0x00B958u, 0x00B958u, 81u
    },
    {
        0x00B959u, 0x00B973u, 82u
    },
    {
        0x00B974u, 0x00B974u, 81u
    },
    {
        0x00B975u, 0x00B98Fu, 82u
    },
    {
        0x00B990u, 0x00B990u, 81u
    },
    {
        0x00B991u, 0x00B9ABu, 82u
    },
    {
        0x00B9ACu, 0x00B9ACu, 81u
    },
    {
        0x00B9ADu, 0x00B9C7u, 82u
    },
    {
        0x00B9C8u, 0x00B9C8u, 81u
    },
    {
        0x00B9C9u, 0x00B9E3u, 82u
    },
    {
        0x00B9E4u, 0x00B9E4u, 81u
    },
    {
        0x00B9E5u, 0x00B9FFu, 82u
    },
    {
        0x00BA00u, 0x00BA00u, 81u
    },
    {
        0x00BA01u, 0x00BA1Bu, 82u
    },
    {
        0x00BA1Cu, 0x00BA1Cu, 81u
    },
    {
        0x00BA1Du, 0x00BA37u, 82u
    },
    {
        0x00BA38u, 0x00BA38u, 81u
    },
    {
        0x00BA39u, 0x00BA53u, 82u
    },
    {
        0x00BA54u, 0x00BA54u, 81u
    },
    {
        0x00BA55u, 0x00BA6Fu, 82u
    },
    {
        0x00BA70u, 0x00BA70u, 81u
    },
    {
        0x00BA71u, 0x00BA8Bu, 82u
    },
    {
        0x00BA8Cu, 0x00BA8Cu, 81u
    },
    {
        0x00BA8Du, 0x00BAA7u, 82u
    },
    {
        0x00BAA8u, 0x00BAA8u, 81u
    },
    {
        0x00BAA9u, 0x00BAC3u, 82u
    },
    {
        0x00BAC4u, 0x00BAC4u, 81u
    },
    {
        0x00BAC5u, 0x00BADFu, 82u
    },
    {
        0x00BAE0u, 0x00BAE0u, 81u
    },
    {
        0x00BAE1u, 0x00BAFBu, 82u
    },
    {
        0x00BAFCu, 0x00BAFCu, 81u
    },
    {
        0x00BAFDu, 0x00BB17u, 82u
    },
    {
        0x00BB18u, 0x00BB18u, 81u
    },
    {
        0x00BB19u, 0x00BB33u, 82u
    },
    {
        0x00BB34u, 0x00BB34u, 81u
    },
    {
        0x00BB35u, 0x00BB4Fu, 82u
    },
    {
        0x00BB50u, 0x00BB50u, 81u
    },
    {
        0x00BB51u, 0x00BB6Bu, 82u
    },
    {
        0x00BB6Cu, 0x00BB6Cu, 81u
    },
    {
        0x00BB6Du, 0x00BB87u, 82u
    },
    {
        0x00BB88u, 0x00BB88u, 81u
    },
    {
        0x00BB89u, 0x00BBA3u, 82u
    },
    {
        0x00BBA4u, 0x00BBA4u, 81u
    },
    {
        0x00BBA5u, 0x00BBBFu, 82u
    },
    {
        0x00BBC0u, 0x00BBC0u, 81u
    },
    {
        0x00BBC1u, 0x00BBDBu, 82u
    },
    {
        0x00BBDCu, 0x00BBDCu, 81u
    },
    {
        0x00BBDDu, 0x00BBF7u, 82u
    },
    {
        0x00BBF8u, 0x00BBF8u, 81u
    },
    {
        0x00BBF9u, 0x00BC13u, 82u
    },
    {
        0x00BC14u, 0x00BC14u, 81u
    },
    {
        0x00BC15u, 0x00BC2Fu, 82u
    },
    {
        0x00BC30u, 0x00BC30u, 81u
    },
    {
        0x00BC31u, 0x00BC4Bu, 82u
    },
    {
        0x00BC4Cu, 0x00BC4Cu, 81u
    },
    {
        0x00BC4Du, 0x00BC67u, 82u
    },
    {
        0x00BC68u, 0x00BC68u, 81u
    },
    {
        0x00BC69u, 0x00BC83u, 82u
    },
    {
        0x00BC84u, 0x00BC84u, 81u
    },
    {
        0x00BC85u, 0x00BC9Fu, 82u
    },
    {
        0x00BCA0u, 0x00BCA0u, 81u
    },
    {
        0x00BCA1u, 0x00BCBBu, 82u
    },
    {
        0x00BCBCu, 0x00BCBCu, 81u
    },
    {
        0x00BCBDu, 0x00BCD7u, 82u
    },
    {
        0x00BCD8u, 0x00BCD8u, 81u
    },
    {
        0x00BCD9u, 0x00BCF3u, 82u
    },
    {
        0x00BCF4u, 0x00BCF4u, 81u
    },
    {
        0x00BCF5u, 0x00BD0Fu, 82u
    },
    {
        0x00BD10u, 0x00BD10u, 81u
    },
    {
        0x00BD11u, 0x00BD2Bu, 82u
    },
    {
        0x00BD2Cu, 0x00BD2Cu, 81u
    },
    {
        0x00BD2Du, 0x00BD47u, 82u
    },
    {
        0x00BD48u, 0x00BD48u, 81u
    },
    {
        0x00BD49u, 0x00BD63u, 82u
    },
    {
        0x00BD64u, 0x00BD64u, 81u
    },
    {
        0x00BD65u, 0x00BD7Fu, 82u
    },
    {
        0x00BD80u, 0x00BD80u, 81u
    },
    {
        0x00BD81u, 0x00BD9Bu, 82u
    },
    {
        0x00BD9Cu, 0x00BD9Cu, 81u
    },
    {
        0x00BD9Du, 0x00BDB7u, 82u
    },
    {
        0x00BDB8u, 0x00BDB8u, 81u
    },
    {
        0x00BDB9u, 0x00BDD3u, 82u
    },
    {
        0x00BDD4u, 0x00BDD4u, 81u
    },
    {
        0x00BDD5u, 0x00BDEFu, 82u
    },
    {
        0x00BDF0u, 0x00BDF0u, 81u
    },
    {
        0x00BDF1u, 0x00BE0Bu, 82u
    },
    {
        0x00BE0Cu, 0x00BE0Cu, 81u
    },
    {
        0x00BE0Du, 0x00BE27u, 82u
    },
    {
        0x00BE28u, 0x00BE28u, 81u
    },
    {
        0x00BE29u, 0x00BE43u, 82u
    },
    {
        0x00BE44u, 0x00BE44u, 81u
    },
    {
        0x00BE45u, 0x00BE5Fu, 82u
    },
    {
        0x00BE60u, 0x00BE60u, 81u
    },
    {
        0x00BE61u, 0x00BE7Bu, 82u
    },
    {
        0x00BE7Cu, 0x00BE7Cu, 81u
    },
    {
        0x00BE7Du, 0x00BE97u, 82u
    },
    {
        0x00BE98u, 0x00BE98u, 81u
    },
    {
        0x00BE99u, 0x00BEB3u, 82u
    },
    {
        0x00BEB4u, 0x00BEB4u, 81u
    },
    {
        0x00BEB5u, 0x00BECFu, 82u
    },
    {
        0x00BED0u, 0x00BED0u, 81u
    },
    {
        0x00BED1u, 0x00BEEBu, 82u
    },
    {
        0x00BEECu, 0x00BEECu, 81u
    },
    {
        0x00BEEDu, 0x00BF07u, 82u
    },
    {
        0x00BF08u, 0x00BF08u, 81u
    },
    {
        0x00BF09u, 0x00BF23u, 82u
    },
    {
        0x00BF24u, 0x00BF24u, 81u
    },
    {
        0x00BF25u, 0x00BF3Fu, 82u
    },
    {
        0x00BF40u, 0x00BF40u, 81u
    },
    {
        0x00BF41u, 0x00BF5Bu, 82u
    },
    {
        0x00BF5Cu, 0x00BF5Cu, 81u
    },
    {
        0x00BF5Du, 0x00BF77u, 82u
    },
    {
        0x00BF78u, 0x00BF78u, 81u
    },
    {
        0x00BF79u, 0x00BF93u, 82u
    },
    {
        0x00BF94u, 0x00BF94u, 81u
    },
    {
        0x00BF95u, 0x00BFAFu, 82u
    },
    {
        0x00BFB0u, 0x00BFB0u, 81u
    },
    {
        0x00BFB1u, 0x00BFCBu, 82u
    },
    {
        0x00BFCCu, 0x00BFCCu, 81u
    },
    {
        0x00BFCDu, 0x00BFE7u, 82u
    },
    {
        0x00BFE8u, 0x00BFE8u, 81u
    },
    {
        0x00BFE9u, 0x00C003u, 82u
    },
    {
        0x00C004u, 0x00C004u, 81u
    },
    {
        0x00C005u, 0x00C01Fu, 82u
    },
    {
        0x00C020u, 0x00C020u, 81u
    },
    {
        0x00C021u, 0x00C03Bu, 82u
    },
    {
        0x00C03Cu, 0x00C03Cu, 81u
    },
    {
        0x00C03Du, 0x00C057u, 82u
    },
    {
        0x00C058u, 0x00C058u, 81u
    },
    {
        0x00C059u, 0x00C073u, 82u
    },
    {
        0x00C074u, 0x00C074u, 81u
    },
    {
        0x00C075u, 0x00C08Fu, 82u
    },
    {
        0x00C090u, 0x00C090u, 81u
    },
    {
        0x00C091u, 0x00C0ABu, 82u
    },
    {
        0x00C0ACu, 0x00C0ACu, 81u
    },
    {
        0x00C0ADu, 0x00C0C7u, 82u
    },
    {
        0x00C0C8u, 0x00C0C8u, 81u
    },
    {
        0x00C0C9u, 0x00C0E3u, 82u
    },
    {
        0x00C0E4u, 0x00C0E4u, 81u
    },
    {
        0x00C0E5u, 0x00C0FFu, 82u
    },
    {
        0x00C100u, 0x00C100u, 81u
    },
    {
        0x00C101u, 0x00C11Bu, 82u
    },
    {
        0x00C11Cu, 0x00C11Cu, 81u
    },
    {
        0x00C11Du, 0x00C137u, 82u
    },
    {
        0x00C138u, 0x00C138u, 81u
    },
    {
        0x00C139u, 0x00C153u, 82u
    },
    {
        0x00C154u, 0x00C154u, 81u
    },
    {
        0x00C155u, 0x00C16Fu, 82u
    },
    {
        0x00C170u, 0x00C170u, 81u
    },
    {
        0x00C171u, 0x00C18Bu, 82u
    },
    {
        0x00C18Cu, 0x00C18Cu, 81u
    },
    {
        0x00C18Du, 0x00C1A7u, 82u
    },
    {
        0x00C1A8u, 0x00C1A8u, 81u
    },
    {
        0x00C1A9u, 0x00C1C3u, 82u
    },
    {
        0x00C1C4u, 0x00C1C4u, 81u
    },
    {
        0x00C1C5u, 0x00C1DFu, 82u
    },
    {
        0x00C1E0u, 0x00C1E0u, 81u
    },
    {
        0x00C1E1u, 0x00C1FBu, 82u
    },
    {
        0x00C1FCu, 0x00C1FCu, 81u
    },
    {
        0x00C1FDu, 0x00C217u, 82u
    },
    {
        0x00C218u, 0x00C218u, 81u
    },
    {
        0x00C219u, 0x00C233u, 82u
    },
    {
        0x00C234u, 0x00C234u, 81u
    },
    {
        0x00C235u, 0x00C24Fu, 82u
    },
    {
        0x00C250u, 0x00C250u, 81u
    },
    {
        0x00C251u, 0x00C26Bu, 82u
    },
    {
        0x00C26Cu, 0x00C26Cu, 81u
    },
    {
        0x00C26Du, 0x00C287u, 82u
    },
    {
        0x00C288u, 0x00C288u, 81u
    },
    {
        0x00C289u, 0x00C2A3u, 82u
    },
    {
        0x00C2A4u, 0x00C2A4u, 81u
    },
    {
        0x00C2A5u, 0x00C2BFu, 82u
    },
    {
        0x00C2C0u, 0x00C2C0u, 81u
    },
    {
        0x00C2C1u, 0x00C2DBu, 82u
    },
    {
        0x00C2DCu, 0x00C2DCu, 81u
    },
    {
        0x00C2DDu, 0x00C2F7u, 82u
    },
    {
        0x00C2F8u, 0x00C2F8u, 81u
    },
    {
        0x00C2F9u, 0x00C313u, 82u
    },
    {
        0x00C314u, 0x00C314u, 81u
    },
    {
        0x00C315u, 0x00C32Fu, 82u
    },
    {
        0x00C330u, 0x00C330u, 81u
    },
    {
        0x00C331u, 0x00C34Bu, 82u
    },
    {
        0x00C34Cu, 0x00C34Cu, 81u
    },
    {
        0x00C34Du, 0x00C367u, 82u
    },
    {
        0x00C368u, 0x00C368u, 81u
    },
    {
        0x00C369u, 0x00C383u, 82u
    },
    {
        0x00C384u, 0x00C384u, 81u
    },
    {
        0x00C385u, 0x00C39Fu, 82u
    },
    {
        0x00C3A0u, 0x00C3A0u, 81u
    },
    {
        0x00C3A1u, 0x00C3BBu, 82u
    },
    {
        0x00C3BCu, 0x00C3BCu, 81u
    },
    {
        0x00C3BDu, 0x00C3D7u, 82u
    },
    {
        0x00C3D8u, 0x00C3D8u, 81u
    },
    {
        0x00C3D9u, 0x00C3F3u, 82u
    },
    {
        0x00C3F4u, 0x00C3F4u, 81u
    },
    {
        0x00C3F5u, 0x00C40Fu, 82u
    },
    {
        0x00C410u, 0x00C410u, 81u
    },
    {
        0x00C411u, 0x00C42Bu, 82u
    },
    {
        0x00C42Cu, 0x00C42Cu, 81u
    },
    {
        0x00C42Du, 0x00C447u, 82u
    },
    {
        0x00C448u, 0x00C448u, 81u
    },
    {
        0x00C449u, 0x00C463u, 82u
    },
    {
        0x00C464u, 0x00C464u, 81u
    },
    {
        0x00C465u, 0x00C47Fu, 82u
    },
    {
        0x00C480u, 0x00C480u, 81u
    },
    {
        0x00C481u, 0x00C49Bu, 82u
    },
    {
        0x00C49Cu, 0x00C49Cu, 81u
    },
    {
        0x00C49Du, 0x00C4B7u, 82u
    },
    {
        0x00C4B8u, 0x00C4B8u, 81u
    },
    {
        0x00C4B9u, 0x00C4D3u, 82u
    },
    {
        0x00C4D4u, 0x00C4D4u, 81u
    },
    {
        0x00C4D5u, 0x00C4EFu, 82u
    },
    {
        0x00C4F0u, 0x00C4F0u, 81u
    },
    {
        0x00C4F1u, 0x00C50Bu, 82u
    },
    {
        0x00C50Cu, 0x00C50Cu, 81u
    },
    {
        0x00C50Du, 0x00C527u, 82u
    },
    {
        0x00C528u, 0x00C528u, 81u
    },
    {
        0x00C529u, 0x00C543u, 82u
    },
    {
        0x00C544u, 0x00C544u, 81u
    },
    {
        0x00C545u, 0x00C55Fu, 82u
    },
    {
        0x00C560u, 0x00C560u, 81u
    },
    {
        0x00C561u, 0x00C57Bu, 82u
    },
    {
        0x00C57Cu, 0x00C57Cu, 81u
    },
    {
        0x00C57Du, 0x00C597u, 82u
    },
    {
        0x00C598u, 0x00C598u, 81u
    },
    {
        0x00C599u, 0x00C5B3u, 82u
    },
    {
        0x00C5B4u, 0x00C5B4u, 81u
    },
    {
        0x00C5B5u, 0x00C5CFu, 82u
    },
    {
        0x00C5D0u, 0x00C5D0u, 81u
    },
    {
        0x00C5D1u, 0x00C5EBu, 82u
    },
    {
        0x00C5ECu, 0x00C5ECu, 81u
    },
    {
        0x00C5EDu, 0x00C607u, 82u
    },
    {
        0x00C608u, 0x00C608u, 81u
    },
    {
        0x00C609u, 0x00C623u, 82u
    },
    {
        0x00C624u, 0x00C624u, 81u
    },
    {
        0x00C625u, 0x00C63Fu, 82u
    },
    {
        0x00C640u, 0x00C640u, 81u
    },
    {
        0x00C641u, 0x00C65Bu, 82u
    },
    {
        0x00C65Cu, 0x00C65Cu, 81u
    },
    {
        0x00C65Du, 0x00C677u, 82u
    },
    {
        0x00C678u, 0x00C678u, 81u
    },
    {
        0x00C679u, 0x00C693u, 82u
    },
    {
        0x00C694u, 0x00C694u, 81u
    },
    {
        0x00C695u, 0x00C6AFu, 82u
    },
    {
        0x00C6B0u, 0x00C6B0u, 81u
    },
    {
        0x00C6B1u, 0x00C6CBu, 82u
    },
    {
        0x00C6CCu, 0x00C6CCu, 81u
    },
    {
        0x00C6CDu, 0x00C6E7u, 82u
    },
    {
        0x00C6E8u, 0x00C6E8u, 81u
    },
    {
        0x00C6E9u, 0x00C703u, 82u
    },
    {
        0x00C704u, 0x00C704u, 81u
    },
    {
        0x00C705u, 0x00C71Fu, 82u
    },
    {
        0x00C720u, 0x00C720u, 81u
    },
    {
        0x00C721u, 0x00C73Bu, 82u
    },
    {
        0x00C73Cu, 0x00C73Cu, 81u
    },
    {
        0x00C73Du, 0x00C757u, 82u
    },
    {
        0x00C758u, 0x00C758u, 81u
    },
    {
        0x00C759u, 0x00C773u, 82u
    },
    {
        0x00C774u, 0x00C774u, 81u
    },
    {
        0x00C775u, 0x00C78Fu, 82u
    },
    {
        0x00C790u, 0x00C790u, 81u
    },
    {
        0x00C791u, 0x00C7ABu, 82u
    },
    {
        0x00C7ACu, 0x00C7ACu, 81u
    },
    {
        0x00C7ADu, 0x00C7C7u, 82u
    },
    {
        0x00C7C8u, 0x00C7C8u, 81u
    },
    {
        0x00C7C9u, 0x00C7E3u, 82u
    },
    {
        0x00C7E4u, 0x00C7E4u, 81u
    },
    {
        0x00C7E5u, 0x00C7FFu, 82u
    },
    {
        0x00C800u, 0x00C800u, 81u
    },
    {
        0x00C801u, 0x00C81Bu, 82u
    },
    {
        0x00C81Cu, 0x00C81Cu, 81u
    },
    {
        0x00C81Du, 0x00C837u, 82u
    },
    {
        0x00C838u, 0x00C838u, 81u
    },
    {
        0x00C839u, 0x00C853u, 82u
    },
    {
        0x00C854u, 0x00C854u, 81u
    },
    {
        0x00C855u, 0x00C86Fu, 82u
    },
    {
        0x00C870u, 0x00C870u, 81u
    },
    {
        0x00C871u, 0x00C88Bu, 82u
    },
    {
        0x00C88Cu, 0x00C88Cu, 81u
    },
    {
        0x00C88Du, 0x00C8A7u, 82u
    },
    {
        0x00C8A8u, 0x00C8A8u, 81u
    },
    {
        0x00C8A9u, 0x00C8C3u, 82u
    },
    {
        0x00C8C4u, 0x00C8C4u, 81u
    },
    {
        0x00C8C5u, 0x00C8DFu, 82u
    },
    {
        0x00C8E0u, 0x00C8E0u, 81u
    },
    {
        0x00C8E1u, 0x00C8FBu, 82u
    },
    {
        0x00C8FCu, 0x00C8FCu, 81u
    },
    {
        0x00C8FDu, 0x00C917u, 82u
    },
    {
        0x00C918u, 0x00C918u, 81u
    },
    {
        0x00C919u, 0x00C933u, 82u
    },
    {
        0x00C934u, 0x00C934u, 81u
    },
    {
        0x00C935u, 0x00C94Fu, 82u
    },
    {
        0x00C950u, 0x00C950u, 81u
    },
    {
        0x00C951u, 0x00C96Bu, 82u
    },
    {
        0x00C96Cu, 0x00C96Cu, 81u
    },
    {
        0x00C96Du, 0x00C987u, 82u
    },
    {
        0x00C988u, 0x00C988u, 81u
    },
    {
        0x00C989u, 0x00C9A3u, 82u
    },
    {
        0x00C9A4u, 0x00C9A4u, 81u
    },
    {
        0x00C9A5u, 0x00C9BFu, 82u
    },
    {
        0x00C9C0u, 0x00C9C0u, 81u
    },
    {
        0x00C9C1u, 0x00C9DBu, 82u
    },
    {
        0x00C9DCu, 0x00C9DCu, 81u
    },
    {
        0x00C9DDu, 0x00C9F7u, 82u
    },
    {
        0x00C9F8u, 0x00C9F8u, 81u
    },
    {
        0x00C9F9u, 0x00CA13u, 82u
    },
    {
        0x00CA14u, 0x00CA14u, 81u
    },
    {
        0x00CA15u, 0x00CA2Fu, 82u
    },
    {
        0x00CA30u, 0x00CA30u, 81u
    },
    {
        0x00CA31u, 0x00CA4Bu, 82u
    },
    {
        0x00CA4Cu, 0x00CA4Cu, 81u
    },
    {
        0x00CA4Du, 0x00CA67u, 82u
    },
    {
        0x00CA68u, 0x00CA68u, 81u
    },
    {
        0x00CA69u, 0x00CA83u, 82u
    },
    {
        0x00CA84u, 0x00CA84u, 81u
    },
    {
        0x00CA85u, 0x00CA9Fu, 82u
    },
    {
        0x00CAA0u, 0x00CAA0u, 81u
    },
    {
        0x00CAA1u, 0x00CABBu, 82u
    },
    {
        0x00CABCu, 0x00CABCu, 81u
    },
    {
        0x00CABDu, 0x00CAD7u, 82u
    },
    {
        0x00CAD8u, 0x00CAD8u, 81u
    },
    {
        0x00CAD9u, 0x00CAF3u, 82u
    },
    {
        0x00CAF4u, 0x00CAF4u, 81u
    },
    {
        0x00CAF5u, 0x00CB0Fu, 82u
    },
    {
        0x00CB10u, 0x00CB10u, 81u
    },
    {
        0x00CB11u, 0x00CB2Bu, 82u
    },
    {
        0x00CB2Cu, 0x00CB2Cu, 81u
    },
    {
        0x00CB2Du, 0x00CB47u, 82u
    },
    {
        0x00CB48u, 0x00CB48u, 81u
    },
    {
        0x00CB49u, 0x00CB63u, 82u
    },
    {
        0x00CB64u, 0x00CB64u, 81u
    },
    {
        0x00CB65u, 0x00CB7Fu, 82u
    },
    {
        0x00CB80u, 0x00CB80u, 81u
    },
    {
        0x00CB81u, 0x00CB9Bu, 82u
    },
    {
        0x00CB9Cu, 0x00CB9Cu, 81u
    },
    {
        0x00CB9Du, 0x00CBB7u, 82u
    },
    {
        0x00CBB8u, 0x00CBB8u, 81u
    },
    {
        0x00CBB9u, 0x00CBD3u, 82u
    },
    {
        0x00CBD4u, 0x00CBD4u, 81u
    },
    {
        0x00CBD5u, 0x00CBEFu, 82u
    },
    {
        0x00CBF0u, 0x00CBF0u, 81u
    },
    {
        0x00CBF1u, 0x00CC0Bu, 82u
    },
    {
        0x00CC0Cu, 0x00CC0Cu, 81u
    },
    {
        0x00CC0Du, 0x00CC27u, 82u
    },
    {
        0x00CC28u, 0x00CC28u, 81u
    },
    {
        0x00CC29u, 0x00CC43u, 82u
    },
    {
        0x00CC44u, 0x00CC44u, 81u
    },
    {
        0x00CC45u, 0x00CC5Fu, 82u
    },
    {
        0x00CC60u, 0x00CC60u, 81u
    },
    {
        0x00CC61u, 0x00CC7Bu, 82u
    },
    {
        0x00CC7Cu, 0x00CC7Cu, 81u
    },
    {
        0x00CC7Du, 0x00CC97u, 82u
    },
    {
        0x00CC98u, 0x00CC98u, 81u
    },
    {
        0x00CC99u, 0x00CCB3u, 82u
    },
    {
        0x00CCB4u, 0x00CCB4u, 81u
    },
    {
        0x00CCB5u, 0x00CCCFu, 82u
    },
    {
        0x00CCD0u, 0x00CCD0u, 81u
    },
    {
        0x00CCD1u, 0x00CCEBu, 82u
    },
    {
        0x00CCECu, 0x00CCECu, 81u
    },
    {
        0x00CCEDu, 0x00CD07u, 82u
    },
    {
        0x00CD08u, 0x00CD08u, 81u
    },
    {
        0x00CD09u, 0x00CD23u, 82u
    },
    {
        0x00CD24u, 0x00CD24u, 81u
    },
    {
        0x00CD25u, 0x00CD3Fu, 82u
    },
    {
        0x00CD40u, 0x00CD40u, 81u
    },
    {
        0x00CD41u, 0x00CD5Bu, 82u
    },
    {
        0x00CD5Cu, 0x00CD5Cu, 81u
    },
    {
        0x00CD5Du, 0x00CD77u, 82u
    },
    {
        0x00CD78u, 0x00CD78u, 81u
    },
    {
        0x00CD79u, 0x00CD93u, 82u
    },
    {
        0x00CD94u, 0x00CD94u, 81u
    },
    {
        0x00CD95u, 0x00CDAFu, 82u
    },
    {
        0x00CDB0u, 0x00CDB0u, 81u
    },
    {
        0x00CDB1u, 0x00CDCBu, 82u
    },
    {
        0x00CDCCu, 0x00CDCCu, 81u
    },
    {
        0x00CDCDu, 0x00CDE7u, 82u
    },
    {
        0x00CDE8u, 0x00CDE8u, 81u
    },
    {
        0x00CDE9u, 0x00CE03u, 82u
    },
    {
        0x00CE04u, 0x00CE04u, 81u
    },
    {
        0x00CE05u, 0x00CE1Fu, 82u
    },
    {
        0x00CE20u, 0x00CE20u, 81u
    },
    {
        0x00CE21u, 0x00CE3Bu, 82u
    },
    {
        0x00CE3Cu, 0x00CE3Cu, 81u
    },
    {
        0x00CE3Du, 0x00CE57u, 82u
    },
    {
        0x00CE58u, 0x00CE58u, 81u
    },
    {
        0x00CE59u, 0x00CE73u, 82u
    },
    {
        0x00CE74u, 0x00CE74u, 81u
    },
    {
        0x00CE75u, 0x00CE8Fu, 82u
    },
    {
        0x00CE90u, 0x00CE90u, 81u
    },
    {
        0x00CE91u, 0x00CEABu, 82u
    },
    {
        0x00CEACu, 0x00CEACu, 81u
    },
    {
        0x00CEADu, 0x00CEC7u, 82u
    },
    {
        0x00CEC8u, 0x00CEC8u, 81u
    },
    {
        0x00CEC9u, 0x00CEE3u, 82u
    },
    {
        0x00CEE4u, 0x00CEE4u, 81u
    },
    {
        0x00CEE5u, 0x00CEFFu, 82u
    },
    {
        0x00CF00u, 0x00CF00u, 81u
    },
    {
        0x00CF01u, 0x00CF1Bu, 82u
    },
    {
        0x00CF1Cu, 0x00CF1Cu, 81u
    },
    {
        0x00CF1Du, 0x00CF37u, 82u
    },
    {
        0x00CF38u, 0x00CF38u, 81u
    },
    {
        0x00CF39u, 0x00CF53u, 82u
    },
    {
        0x00CF54u, 0x00CF54u, 81u
    },
    {
        0x00CF55u, 0x00CF6Fu, 82u
    },
    {
        0x00CF70u, 0x00CF70u, 81u
    },
    {
        0x00CF71u, 0x00CF8Bu, 82u
    },
    {
        0x00CF8Cu, 0x00CF8Cu, 81u
    },
    {
        0x00CF8Du, 0x00CFA7u, 82u
    },
    {
        0x00CFA8u, 0x00CFA8u, 81u
    },
    {
        0x00CFA9u, 0x00CFC3u, 82u
    },
    {
        0x00CFC4u, 0x00CFC4u, 81u
    },
    {
        0x00CFC5u, 0x00CFDFu, 82u
    },
    {
        0x00CFE0u, 0x00CFE0u, 81u
    },
    {
        0x00CFE1u, 0x00CFFBu, 82u
    },
    {
        0x00CFFCu, 0x00CFFCu, 81u
    },
    {
        0x00CFFDu, 0x00D017u, 82u
    },
    {
        0x00D018u, 0x00D018u, 81u
    },
    {
        0x00D019u, 0x00D033u, 82u
    },
    {
        0x00D034u, 0x00D034u, 81u
    },
    {
        0x00D035u, 0x00D04Fu, 82u
    },
    {
        0x00D050u, 0x00D050u, 81u
    },
    {
        0x00D051u, 0x00D06Bu, 82u
    },
    {
        0x00D06Cu, 0x00D06Cu, 81u
    },
    {
        0x00D06Du, 0x00D087u, 82u
    },
    {
        0x00D088u, 0x00D088u, 81u
    },
    {
        0x00D089u, 0x00D0A3u, 82u
    },
    {
        0x00D0A4u, 0x00D0A4u, 81u
    },
    {
        0x00D0A5u, 0x00D0BFu, 82u
    },
    {
        0x00D0C0u, 0x00D0C0u, 81u
    },
    {
        0x00D0C1u, 0x00D0DBu, 82u
    },
    {
        0x00D0DCu, 0x00D0DCu, 81u
    },
    {
        0x00D0DDu, 0x00D0F7u, 82u
    },
    {
        0x00D0F8u, 0x00D0F8u, 81u
    },
    {
        0x00D0F9u, 0x00D113u, 82u
    },
    {
        0x00D114u, 0x00D114u, 81u
    },
    {
        0x00D115u, 0x00D12Fu, 82u
    },
    {
        0x00D130u, 0x00D130u, 81u
    },
    {
        0x00D131u, 0x00D14Bu, 82u
    },
    {
        0x00D14Cu, 0x00D14Cu, 81u
    },
    {
        0x00D14Du, 0x00D167u, 82u
    },
    {
        0x00D168u, 0x00D168u, 81u
    },
    {
        0x00D169u, 0x00D183u, 82u
    },
    {
        0x00D184u, 0x00D184u, 81u
    },
    {
        0x00D185u, 0x00D19Fu, 82u
    },
    {
        0x00D1A0u, 0x00D1A0u, 81u
    },
    {
        0x00D1A1u, 0x00D1BBu, 82u
    },
    {
        0x00D1BCu, 0x00D1BCu, 81u
    },
    {
        0x00D1BDu, 0x00D1D7u, 82u
    },
    {
        0x00D1D8u, 0x00D1D8u, 81u
    },
    {
        0x00D1D9u, 0x00D1F3u, 82u
    },
    {
        0x00D1F4u, 0x00D1F4u, 81u
    },
    {
        0x00D1F5u, 0x00D20Fu, 82u
    },
    {
        0x00D210u, 0x00D210u, 81u
    },
    {
        0x00D211u, 0x00D22Bu, 82u
    },
    {
        0x00D22Cu, 0x00D22Cu, 81u
    },
    {
        0x00D22Du, 0x00D247u, 82u
    },
    {
        0x00D248u, 0x00D248u, 81u
    },
    {
        0x00D249u, 0x00D263u, 82u
    },
    {
        0x00D264u, 0x00D264u, 81u
    },
    {
        0x00D265u, 0x00D27Fu, 82u
    },
    {
        0x00D280u, 0x00D280u, 81u
    },
    {
        0x00D281u, 0x00D29Bu, 82u
    },
    {
        0x00D29Cu, 0x00D29Cu, 81u
    },
    {
        0x00D29Du, 0x00D2B7u, 82u
    },
    {
        0x00D2B8u, 0x00D2B8u, 81u
    },
    {
        0x00D2B9u, 0x00D2D3u, 82u
    },
    {
        0x00D2D4u, 0x00D2D4u, 81u
    },
    {
        0x00D2D5u, 0x00D2EFu, 82u
    },
    {
        0x00D2F0u, 0x00D2F0u, 81u
    },
    {
        0x00D2F1u, 0x00D30Bu, 82u
    },
    {
        0x00D30Cu, 0x00D30Cu, 81u
    },
    {
        0x00D30Du, 0x00D327u, 82u
    },
    {
        0x00D328u, 0x00D328u, 81u
    },
    {
        0x00D329u, 0x00D343u, 82u
    },
    {
        0x00D344u, 0x00D344u, 81u
    },
    {
        0x00D345u, 0x00D35Fu, 82u
    },
    {
        0x00D360u, 0x00D360u, 81u
    },
    {
        0x00D361u, 0x00D37Bu, 82u
    },
    {
        0x00D37Cu, 0x00D37Cu, 81u
    },
    {
        0x00D37Du, 0x00D397u, 82u
    },
    {
        0x00D398u, 0x00D398u, 81u
    },
    {
        0x00D399u, 0x00D3B3u, 82u
    },
    {
        0x00D3B4u, 0x00D3B4u, 81u
    },
    {
        0x00D3B5u, 0x00D3CFu, 82u
    },
    {
        0x00D3D0u, 0x00D3D0u, 81u
    },
    {
        0x00D3D1u, 0x00D3EBu, 82u
    },
    {
        0x00D3ECu, 0x00D3ECu, 81u
    },
    {
        0x00D3EDu, 0x00D407u, 82u
    },
    {
        0x00D408u, 0x00D408u, 81u
    },
    {
        0x00D409u, 0x00D423u, 82u
    },
    {
        0x00D424u, 0x00D424u, 81u
    },
    {
        0x00D425u, 0x00D43Fu, 82u
    },
    {
        0x00D440u, 0x00D440u, 81u
    },
    {
        0x00D441u, 0x00D45Bu, 82u
    },
    {
        0x00D45Cu, 0x00D45Cu, 81u
    },
    {
        0x00D45Du, 0x00D477u, 82u
    },
    {
        0x00D478u, 0x00D478u, 81u
    },
    {
        0x00D479u, 0x00D493u, 82u
    },
    {
        0x00D494u, 0x00D494u, 81u
    },
    {
        0x00D495u, 0x00D4AFu, 82u
    },
    {
        0x00D4B0u, 0x00D4B0u, 81u
    },
    {
        0x00D4B1u, 0x00D4CBu, 82u
    },
    {
        0x00D4CCu, 0x00D4CCu, 81u
    },
    {
        0x00D4CDu, 0x00D4E7u, 82u
    },
    {
        0x00D4E8u, 0x00D4E8u, 81u
    },
    {
        0x00D4E9u, 0x00D503u, 82u
    },
    {
        0x00D504u, 0x00D504u, 81u
    },
    {
        0x00D505u, 0x00D51Fu, 82u
    },
    {
        0x00D520u, 0x00D520u, 81u
    },
    {
        0x00D521u, 0x00D53Bu, 82u
    },
    {
        0x00D53Cu, 0x00D53Cu, 81u
    },
    {
        0x00D53Du, 0x00D557u, 82u
    },
    {
        0x00D558u, 0x00D558u, 81u
    },
    {
        0x00D559u, 0x00D573u, 82u
    },
    {
        0x00D574u, 0x00D574u, 81u
    },
    {
        0x00D575u, 0x00D58Fu, 82u
    },
    {
        0x00D590u, 0x00D590u, 81u
    },
    {
        0x00D591u, 0x00D5ABu, 82u
    },
    {
        0x00D5ACu, 0x00D5ACu, 81u
    },
    {
        0x00D5ADu, 0x00D5C7u, 82u
    },
    {
        0x00D5C8u, 0x00D5C8u, 81u
    },
    {
        0x00D5C9u, 0x00D5E3u, 82u
    },
    {
        0x00D5E4u, 0x00D5E4u, 81u
    },
    {
        0x00D5E5u, 0x00D5FFu, 82u
    },
    {
        0x00D600u, 0x00D600u, 81u
    },
    {
        0x00D601u, 0x00D61Bu, 82u
    },
    {
        0x00D61Cu, 0x00D61Cu, 81u
    },
    {
        0x00D61Du, 0x00D637u, 82u
    },
    {
        0x00D638u, 0x00D638u, 81u
    },
    {
        0x00D639u, 0x00D653u, 82u
    },
    {
        0x00D654u, 0x00D654u, 81u
    },
    {
        0x00D655u, 0x00D66Fu, 82u
    },
    {
        0x00D670u, 0x00D670u, 81u
    },
    {
        0x00D671u, 0x00D68Bu, 82u
    },
    {
        0x00D68Cu, 0x00D68Cu, 81u
    },
    {
        0x00D68Du, 0x00D6A7u, 82u
    },
    {
        0x00D6A8u, 0x00D6A8u, 81u
    },
    {
        0x00D6A9u, 0x00D6C3u, 82u
    },
    {
        0x00D6C4u, 0x00D6C4u, 81u
    },
    {
        0x00D6C5u, 0x00D6DFu, 82u
    },
    {
        0x00D6E0u, 0x00D6E0u, 81u
    },
    {
        0x00D6E1u, 0x00D6FBu, 82u
    },
    {
        0x00D6FCu, 0x00D6FCu, 81u
    },
    {
        0x00D6FDu, 0x00D717u, 82u
    },
    {
        0x00D718u, 0x00D718u, 81u
    },
    {
        0x00D719u, 0x00D733u, 82u
    },
    {
        0x00D734u, 0x00D734u, 81u
    },
    {
        0x00D735u, 0x00D74Fu, 82u
    },
    {
        0x00D750u, 0x00D750u, 81u
    },
    {
        0x00D751u, 0x00D76Bu, 82u
    },
    {
        0x00D76Cu, 0x00D76Cu, 81u
    },
    {
        0x00D76Du, 0x00D787u, 82u
    },
    {
        0x00D788u, 0x00D788u, 81u
    },
    {
        0x00D789u, 0x00D7A3u, 82u
    },
    {
        0x00D7B0u, 0x00D7C6u, 27u
    },
    {
        0x00D7CBu, 0x00D7FBu, 26u
    },
    {
        0x00F900u, 0x00FAFFu, 86u
    },
    {
        0x00FB1Du, 0x00FB1Du, 20u
    },
    {
        0x00FB1Eu, 0x00FB1Eu, 10u
    },
    {
        0x00FB1Fu, 0x00FB28u, 20u
    },
    {
        0x00FB2Au, 0x00FB36u, 20u
    },
    {
        0x00FB38u, 0x00FB3Cu, 20u
    },
    {
        0x00FB3Eu, 0x00FB3Eu, 20u
    },
    {
        0x00FB40u, 0x00FB41u, 20u
    },
    {
        0x00FB43u, 0x00FB44u, 20u
    },
    {
        0x00FB46u, 0x00FB4Fu, 20u
    },
    {
        0x00FD3Eu, 0x00FD3Eu, 9u
    },
    {
        0x00FD3Fu, 0x00FD3Fu, 32u
    },
    {
        0x00FDFCu, 0x00FDFCu, 33u
    },
    {
        0x00FE00u, 0x00FE0Fu, 10u
    },
    {
        0x00FE10u, 0x00FE12u, 73u
    },
    {
        0x00FE13u, 0x00FE14u, 94u
    },
    {
        0x00FE15u, 0x00FE16u, 79u
    },
    {
        0x00FE17u, 0x00FE17u, 96u
    },
    {
        0x00FE18u, 0x00FE18u, 73u
    },
    {
        0x00FE19u, 0x00FE19u, 87u
    },
    {
        0x00FE20u, 0x00FE20u, 16u
    },
    {
        0x00FE21u, 0x00FE21u, 10u
    },
    {
        0x00FE22u, 0x00FE22u, 16u
    },
    {
        0x00FE23u, 0x00FE23u, 10u
    },
    {
        0x00FE24u, 0x00FE24u, 16u
    },
    {
        0x00FE25u, 0x00FE25u, 10u
    },
    {
        0x00FE26u, 0x00FE27u, 16u
    },
    {
        0x00FE28u, 0x00FE28u, 10u
    },
    {
        0x00FE29u, 0x00FE29u, 16u
    },
    {
        0x00FE2Au, 0x00FE2Au, 10u
    },
    {
        0x00FE2Bu, 0x00FE2Bu, 16u
    },
    {
        0x00FE2Cu, 0x00FE2Cu, 10u
    },
    {
        0x00FE2Du, 0x00FE2Eu, 16u
    },
    {
        0x00FE2Fu, 0x00FE2Fu, 10u
    },
    {
        0x00FE30u, 0x00FE34u, 86u
    },
    {
        0x00FE35u, 0x00FE35u, 96u
    },
    {
        0x00FE36u, 0x00FE36u, 73u
    },
    {
        0x00FE37u, 0x00FE37u, 96u
    },
    {
        0x00FE38u, 0x00FE38u, 73u
    },
    {
        0x00FE39u, 0x00FE39u, 96u
    },
    {
        0x00FE3Au, 0x00FE3Au, 73u
    },
    {
        0x00FE3Bu, 0x00FE3Bu, 96u
    },
    {
        0x00FE3Cu, 0x00FE3Cu, 73u
    },
    {
        0x00FE3Du, 0x00FE3Du, 96u
    },
    {
        0x00FE3Eu, 0x00FE3Eu, 73u
    },
    {
        0x00FE3Fu, 0x00FE3Fu, 96u
    },
    {
        0x00FE40u, 0x00FE40u, 73u
    },
    {
        0x00FE41u, 0x00FE41u, 96u
    },
    {
        0x00FE42u, 0x00FE42u, 73u
    },
    {
        0x00FE43u, 0x00FE43u, 96u
    },
    {
        0x00FE44u, 0x00FE44u, 73u
    },
    {
        0x00FE45u, 0x00FE46u, 86u
    },
    {
        0x00FE47u, 0x00FE47u, 96u
    },
    {
        0x00FE48u, 0x00FE48u, 73u
    },
    {
        0x00FE49u, 0x00FE4Fu, 86u
    },
    {
        0x00FE50u, 0x00FE50u, 73u
    },
    {
        0x00FE51u, 0x00FE51u, 86u
    },
    {
        0x00FE52u, 0x00FE52u, 73u
    },
    {
        0x00FE54u, 0x00FE55u, 94u
    },
    {
        0x00FE56u, 0x00FE57u, 79u
    },
    {
        0x00FE58u, 0x00FE58u, 86u
    },
    {
        0x00FE59u, 0x00FE59u, 96u
    },
    {
        0x00FE5Au, 0x00FE5Au, 73u
    },
    {
        0x00FE5Bu, 0x00FE5Bu, 96u
    },
    {
        0x00FE5Cu, 0x00FE5Cu, 73u
    },
    {
        0x00FE5Du, 0x00FE5Du, 96u
    },
    {
        0x00FE5Eu, 0x00FE5Eu, 73u
    },
    {
        0x00FE5Fu, 0x00FE66u, 86u
    },
    {
        0x00FE68u, 0x00FE68u, 86u
    },
    {
        0x00FE69u, 0x00FE69u, 98u
    },
    {
        0x00FE6Au, 0x00FE6Au, 97u
    },
    {
        0x00FE6Bu, 0x00FE6Bu, 86u
    },
    {
        0x00FEFFu, 0x00FEFFu, 41u
    },
    {
        0x00FF01u, 0x00FF01u, 79u
    },
    {
        0x00FF02u, 0x00FF03u, 86u
    },
    {
        0x00FF04u, 0x00FF04u, 98u
    },
    {
        0x00FF05u, 0x00FF05u, 97u
    },
    {
        0x00FF06u, 0x00FF07u, 86u
    },
    {
        0x00FF08u, 0x00FF08u, 96u
    },
    {
        0x00FF09u, 0x00FF09u, 73u
    },
    {
        0x00FF0Au, 0x00FF0Bu, 86u
    },
    {
        0x00FF0Cu, 0x00FF0Cu, 73u
    },
    {
        0x00FF0Du, 0x00FF0Du, 86u
    },
    {
        0x00FF0Eu, 0x00FF0Eu, 73u
    },
    {
        0x00FF0Fu, 0x00FF19u, 86u
    },
    {
        0x00FF1Au, 0x00FF1Bu, 94u
    },
    {
        0x00FF1Cu, 0x00FF1Eu, 86u
    },
    {
        0x00FF1Fu, 0x00FF1Fu, 79u
    },
    {
        0x00FF20u, 0x00FF3Au, 86u
    },
    {
        0x00FF3Bu, 0x00FF3Bu, 96u
    },
    {
        0x00FF3Cu, 0x00FF3Cu, 86u
    },
    {
        0x00FF3Du, 0x00FF3Du, 73u
    },
    {
        0x00FF3Eu, 0x00FF5Au, 86u
    },
    {
        0x00FF5Bu, 0x00FF5Bu, 96u
    },
    {
        0x00FF5Cu, 0x00FF5Cu, 86u
    },
    {
        0x00FF5Du, 0x00FF5Du, 73u
    },
    {
        0x00FF5Eu, 0x00FF5Eu, 86u
    },
    {
        0x00FF5Fu, 0x00FF5Fu, 96u
    },
    {
        0x00FF60u, 0x00FF61u, 73u
    },
    {
        0x00FF62u, 0x00FF62u, 96u
    },
    {
        0x00FF63u, 0x00FF64u, 73u
    },
    {
        0x00FF65u, 0x00FF65u, 94u
    },
    {
        0x00FF66u, 0x00FF66u, 86u
    },
    {
        0x00FF67u, 0x00FF70u, 94u
    },
    {
        0x00FF71u, 0x00FF9Du, 86u
    },
    {
        0x00FF9Eu, 0x00FF9Fu, 94u
    },
    {
        0x00FFA0u, 0x00FFBEu, 86u
    },
    {
        0x00FFC2u, 0x00FFC7u, 86u
    },
    {
        0x00FFCAu, 0x00FFCFu, 86u
    },
    {
        0x00FFD2u, 0x00FFD7u, 86u
    },
    {
        0x00FFDAu, 0x00FFDCu, 86u
    },
    {
        0x00FFE0u, 0x00FFE0u, 97u
    },
    {
        0x00FFE1u, 0x00FFE1u, 98u
    },
    {
        0x00FFE2u, 0x00FFE4u, 86u
    },
    {
        0x00FFE5u, 0x00FFE6u, 98u
    },
    {
        0x00FFE8u, 0x00FFEEu, 64u
    },
    {
        0x00FFF9u, 0x00FFFBu, 10u
    },
    {
        0x00FFFCu, 0x00FFFCu, 8u
    },
    {
        0x010100u, 0x010102u, 5u
    },
    {
        0x0101FDu, 0x0101FDu, 10u
    },
    {
        0x0102E0u, 0x0102E0u, 10u
    },
    {
        0x010376u, 0x01037Au, 10u
    },
    {
        0x01039Fu, 0x01039Fu, 5u
    },
    {
        0x0103D0u, 0x0103D0u, 5u
    },
    {
        0x0104A0u, 0x0104A9u, 31u
    },
    {
        0x010857u, 0x010857u, 5u
    },
    {
        0x01091Fu, 0x01091Fu, 5u
    },
    {
        0x010A01u, 0x010A03u, 10u
    },
    {
        0x010A05u, 0x010A06u, 10u
    },
    {
        0x010A0Cu, 0x010A0Fu, 10u
    },
    {
        0x010A38u, 0x010A3Au, 10u
    },
    {
        0x010A3Fu, 0x010A3Fu, 10u
    },
    {
        0x010A50u, 0x010A57u, 5u
    },
    {
        0x010AE5u, 0x010AE6u, 10u
    },
    {
        0x010AF0u, 0x010AF5u, 5u
    },
    {
        0x010AF6u, 0x010AF6u, 23u
    },
    {
        0x010B39u, 0x010B3Fu, 5u
    },
    {
        0x010D24u, 0x010D27u, 10u
    },
    {
        0x010D30u, 0x010D39u, 31u
    },
    {
        0x010D40u, 0x010D49u, 31u
    },
    {
        0x010D69u, 0x010D6Du, 10u
    },
    {
        0x010D6Eu, 0x010D6Eu, 19u
    },
    {
        0x010EABu, 0x010EACu, 10u
    },
    {
        0x010EADu, 0x010EADu, 19u
    },
    {
        0x010ED0u, 0x010ED0u, 5u
    },
    {
        0x010EFAu, 0x010EFFu, 10u
    },
    {
        0x010F46u, 0x010F50u, 10u
    },
    {
        0x010F82u, 0x010F85u, 10u
    },
    {
        0x011000u, 0x011002u, 10u
    },
    {
        0x011003u, 0x011004u, 2u
    },
    {
        0x011005u, 0x011037u, 1u
    },
    {
        0x011038u, 0x011045u, 10u
    },
    {
        0x011046u, 0x011046u, 40u
    },
    {
        0x011047u, 0x011048u, 5u
    },
    {
        0x011049u, 0x01104Du, 22u
    },
    {
        0x011052u, 0x011065u, 22u
    },
    {
        0x011066u, 0x01106Fu, 3u
    },
    {
        0x011070u, 0x011070u, 10u
    },
    {
        0x011071u, 0x011072u, 1u
    },
    {
        0x011073u, 0x011074u, 10u
    },
    {
        0x011075u, 0x011075u, 1u
    },
    {
        0x01107Fu, 0x01107Fu, 16u
    },
    {
        0x011080u, 0x011082u, 10u
    },
    {
        0x0110B0u, 0x0110BAu, 10u
    },
    {
        0x0110BDu, 0x0110BDu, 31u
    },
    {
        0x0110BEu, 0x0110C1u, 5u
    },
    {
        0x0110C2u, 0x0110C2u, 10u
    },
    {
        0x0110CDu, 0x0110CDu, 31u
    },
    {
        0x0110F0u, 0x0110F9u, 31u
    },
    {
        0x011100u, 0x011102u, 10u
    },
    {
        0x011127u, 0x011134u, 10u
    },
    {
        0x011136u, 0x01113Fu, 31u
    },
    {
        0x011140u, 0x011143u, 5u
    },
    {
        0x011145u, 0x011146u, 10u
    },
    {
        0x011173u, 0x011173u, 10u
    },
    {
        0x011175u, 0x011175u, 6u
    },
    {
        0x011180u, 0x011182u, 10u
    },
    {
        0x0111B3u, 0x0111C0u, 10u
    },
    {
        0x0111C5u, 0x0111C6u, 5u
    },
    {
        0x0111C8u, 0x0111C8u, 5u
    },
    {
        0x0111C9u, 0x0111CCu, 10u
    },
    {
        0x0111CEu, 0x0111CFu, 10u
    },
    {
        0x0111D0u, 0x0111D9u, 31u
    },
    {
        0x0111DBu, 0x0111DBu, 6u
    },
    {
        0x0111DDu, 0x0111DFu, 5u
    },
    {
        0x01122Cu, 0x011237u, 10u
    },
    {
        0x011238u, 0x011239u, 5u
    },
    {
        0x01123Bu, 0x01123Cu, 5u
    },
    {
        0x01123Eu, 0x01123Eu, 10u
    },
    {
        0x011241u, 0x011241u, 10u
    },
    {
        0x0112A9u, 0x0112A9u, 5u
    },
    {
        0x0112DFu, 0x0112EAu, 10u
    },
    {
        0x0112F0u, 0x0112F9u, 31u
    },
    {
        0x011300u, 0x011303u, 10u
    },
    {
        0x011305u, 0x01130Cu, 1u
    },
    {
        0x01130Fu, 0x011310u, 1u
    },
    {
        0x011313u, 0x011328u, 1u
    },
    {
        0x01132Au, 0x011330u, 1u
    },
    {
        0x011332u, 0x011333u, 1u
    },
    {
        0x011335u, 0x011339u, 1u
    },
    {
        0x01133Bu, 0x01133Cu, 10u
    },
    {
        0x01133Du, 0x01133Du, 5u
    },
    {
        0x01133Eu, 0x011344u, 10u
    },
    {
        0x011347u, 0x011348u, 10u
    },
    {
        0x01134Bu, 0x01134Cu, 10u
    },
    {
        0x01134Du, 0x01134Du, 40u
    },
    {
        0x011350u, 0x011350u, 3u
    },
    {
        0x011357u, 0x011357u, 10u
    },
    {
        0x01135Du, 0x01135Du, 5u
    },
    {
        0x01135Eu, 0x01135Fu, 3u
    },
    {
        0x011360u, 0x011361u, 1u
    },
    {
        0x011362u, 0x011363u, 10u
    },
    {
        0x011366u, 0x01136Cu, 10u
    },
    {
        0x011370u, 0x011374u, 10u
    },
    {
        0x011380u, 0x011389u, 3u
    },
    {
        0x01138Bu, 0x01138Bu, 3u
    },
    {
        0x01138Eu, 0x01138Eu, 3u
    },
    {
        0x011390u, 0x011391u, 3u
    },
    {
        0x011392u, 0x0113B5u, 1u
    },
    {
        0x0113B7u, 0x0113B7u, 22u
    },
    {
        0x0113B8u, 0x0113C0u, 10u
    },
    {
        0x0113C2u, 0x0113C2u, 10u
    },
    {
        0x0113C5u, 0x0113C5u, 10u
    },
    {
        0x0113C7u, 0x0113CAu, 10u
    },
    {
        0x0113CCu, 0x0113CFu, 10u
    },
    {
        0x0113D0u, 0x0113D0u, 40u
    },
    {
        0x0113D1u, 0x0113D1u, 2u
    },
    {
        0x0113D2u, 0x0113D2u, 10u
    },
    {
        0x0113D3u, 0x0113D5u, 22u
    },
    {
        0x0113D7u, 0x0113D8u, 22u
    },
    {
        0x0113E1u, 0x0113E2u, 10u
    },
    {
        0x011435u, 0x011446u, 10u
    },
    {
        0x01144Bu, 0x01144Eu, 5u
    },
    {
        0x011450u, 0x011459u, 31u
    },
    {
        0x01145Au, 0x01145Bu, 5u
    },
    {
        0x01145Eu, 0x01145Eu, 10u
    },
    {
        0x0114B0u, 0x0114C3u, 10u
    },
    {
        0x0114D0u, 0x0114D9u, 31u
    },
    {
        0x0115AFu, 0x0115B5u, 10u
    },
    {
        0x0115B8u, 0x0115C0u, 10u
    },
    {
        0x0115C1u, 0x0115C1u, 6u
    },
    {
        0x0115C2u, 0x0115C3u, 5u
    },
    {
        0x0115C4u, 0x0115C5u, 15u
    },
    {
        0x0115C9u, 0x0115D7u, 5u
    },
    {
        0x0115DCu, 0x0115DDu, 10u
    },
    {
        0x011630u, 0x011640u, 10u
    },
    {
        0x011641u, 0x011642u, 5u
    },
    {
        0x011650u, 0x011659u, 31u
    },
    {
        0x011660u, 0x01166Cu, 6u
    },
    {
        0x0116ABu, 0x0116B7u, 10u
    },
    {
        0x0116C0u, 0x0116C9u, 31u
    },
    {
        0x0116D0u, 0x0116E3u, 31u
    },
    {
        0x01171Du, 0x01172Bu, 10u
    },
    {
        0x011730u, 0x011739u, 31u
    },
    {
        0x01173Cu, 0x01173Eu, 5u
    },
    {
        0x01182Cu, 0x01183Au, 10u
    },
    {
        0x0118E0u, 0x0118E9u, 31u
    },
    {
        0x011900u, 0x011906u, 1u
    },
    {
        0x011909u, 0x011909u, 1u
    },
    {
        0x01190Cu, 0x011913u, 1u
    },
    {
        0x011915u, 0x011916u, 1u
    },
    {
        0x011918u, 0x01192Fu, 1u
    },
    {
        0x011930u, 0x011935u, 10u
    },
    {
        0x011937u, 0x011938u, 10u
    },
    {
        0x01193Bu, 0x01193Du, 10u
    },
    {
        0x01193Eu, 0x01193Eu, 40u
    },
    {
        0x01193Fu, 0x01193Fu, 2u
    },
    {
        0x011940u, 0x011940u, 10u
    },
    {
        0x011941u, 0x011941u, 2u
    },
    {
        0x011942u, 0x011943u, 10u
    },
    {
        0x011944u, 0x011946u, 5u
    },
    {
        0x011950u, 0x011959u, 3u
    },
    {
        0x0119D1u, 0x0119D7u, 10u
    },
    {
        0x0119DAu, 0x0119E0u, 10u
    },
    {
        0x0119E2u, 0x0119E2u, 6u
    },
    {
        0x0119E4u, 0x0119E4u, 10u
    },
    {
        0x011A01u, 0x011A0Au, 10u
    },
    {
        0x011A33u, 0x011A39u, 10u
    },
    {
        0x011A3Bu, 0x011A3Eu, 10u
    },
    {
        0x011A3Fu, 0x011A3Fu, 6u
    },
    {
        0x011A41u, 0x011A44u, 5u
    },
    {
        0x011A45u, 0x011A45u, 6u
    },
    {
        0x011A47u, 0x011A47u, 10u
    },
    {
        0x011A51u, 0x011A5Bu, 10u
    },
    {
        0x011A8Au, 0x011A99u, 10u
    },
    {
        0x011A9Au, 0x011A9Cu, 5u
    },
    {
        0x011A9Eu, 0x011AA0u, 6u
    },
    {
        0x011AA1u, 0x011AA2u, 5u
    },
    {
        0x011B00u, 0x011B09u, 6u
    },
    {
        0x011B60u, 0x011B67u, 10u
    },
    {
        0x011BF0u, 0x011BF9u, 31u
    },
    {
        0x011C2Fu, 0x011C36u, 10u
    },
    {
        0x011C38u, 0x011C3Fu, 10u
    },
    {
        0x011C41u, 0x011C45u, 5u
    },
    {
        0x011C50u, 0x011C59u, 31u
    },
    {
        0x011C70u, 0x011C70u, 6u
    },
    {
        0x011C71u, 0x011C71u, 15u
    },
    {
        0x011C92u, 0x011CA7u, 10u
    },
    {
        0x011CA9u, 0x011CB6u, 10u
    },
    {
        0x011D31u, 0x011D36u, 10u
    },
    {
        0x011D3Au, 0x011D3Au, 10u
    },
    {
        0x011D3Cu, 0x011D3Du, 10u
    },
    {
        0x011D3Fu, 0x011D45u, 10u
    },
    {
        0x011D47u, 0x011D47u, 10u
    },
    {
        0x011D50u, 0x011D59u, 31u
    },
    {
        0x011D8Au, 0x011D8Eu, 10u
    },
    {
        0x011D90u, 0x011D91u, 10u
    },
    {
        0x011D93u, 0x011D97u, 10u
    },
    {
        0x011DA0u, 0x011DA9u, 31u
    },
    {
        0x011DE0u, 0x011DE9u, 31u
    },
    {
        0x011EE0u, 0x011EF1u, 3u
    },
    {
        0x011EF2u, 0x011EF2u, 5u
    },
    {
        0x011EF3u, 0x011EF6u, 10u
    },
    {
        0x011EF7u, 0x011EF8u, 5u
    },
    {
        0x011F00u, 0x011F01u, 10u
    },
    {
        0x011F02u, 0x011F02u, 2u
    },
    {
        0x011F03u, 0x011F03u, 10u
    },
    {
        0x011F04u, 0x011F10u, 1u
    },
    {
        0x011F12u, 0x011F33u, 1u
    },
    {
        0x011F34u, 0x011F3Au, 10u
    },
    {
        0x011F3Eu, 0x011F41u, 10u
    },
    {
        0x011F42u, 0x011F42u, 40u
    },
    {
        0x011F43u, 0x011F44u, 5u
    },
    {
        0x011F45u, 0x011F4Fu, 22u
    },
    {
        0x011F50u, 0x011F59u, 3u
    },
    {
        0x011F5Au, 0x011F5Au, 10u
    },
    {
        0x011FDDu, 0x011FE0u, 33u
    },
    {
        0x011FFFu, 0x011FFFu, 5u
    },
    {
        0x012470u, 0x012474u, 5u
    },
    {
        0x013258u, 0x01325Au, 32u
    },
    {
        0x01325Bu, 0x01325Du, 9u
    },
    {
        0x013282u, 0x013282u, 9u
    },
    {
        0x013286u, 0x013286u, 32u
    },
    {
        0x013287u, 0x013287u, 9u
    },
    {
        0x013288u, 0x013288u, 32u
    },
    {
        0x013289u, 0x013289u, 9u
    },
    {
        0x013379u, 0x013379u, 32u
    },
    {
        0x01337Au, 0x01337Bu, 9u
    },
    {
        0x01342Fu, 0x01342Fu, 32u
    },
    {
        0x013430u, 0x013436u, 16u
    },
    {
        0x013437u, 0x013437u, 32u
    },
    {
        0x013438u, 0x013438u, 9u
    },
    {
        0x013439u, 0x01343Bu, 16u
    },
    {
        0x01343Cu, 0x01343Cu, 32u
    },
    {
        0x01343Du, 0x01343Du, 9u
    },
    {
        0x01343Eu, 0x01343Eu, 32u
    },
    {
        0x01343Fu, 0x01343Fu, 9u
    },
    {
        0x013440u, 0x013440u, 10u
    },
    {
        0x013447u, 0x013455u, 10u
    },
    {
        0x0145CEu, 0x0145CEu, 32u
    },
    {
        0x0145CFu, 0x0145CFu, 9u
    },
    {
        0x016100u, 0x01611Du, 3u
    },
    {
        0x01611Eu, 0x01612Fu, 10u
    },
    {
        0x016130u, 0x016139u, 3u
    },
    {
        0x016A60u, 0x016A69u, 31u
    },
    {
        0x016A6Eu, 0x016A6Fu, 5u
    },
    {
        0x016AC0u, 0x016AC9u, 31u
    },
    {
        0x016AF0u, 0x016AF4u, 10u
    },
    {
        0x016AF5u, 0x016AF5u, 5u
    },
    {
        0x016B30u, 0x016B36u, 10u
    },
    {
        0x016B37u, 0x016B39u, 5u
    },
    {
        0x016B44u, 0x016B44u, 5u
    },
    {
        0x016B50u, 0x016B59u, 31u
    },
    {
        0x016D6Eu, 0x016D6Fu, 5u
    },
    {
        0x016D70u, 0x016D79u, 31u
    },
    {
        0x016E97u, 0x016E98u, 5u
    },
    {
        0x016F4Fu, 0x016F4Fu, 10u
    },
    {
        0x016F51u, 0x016F87u, 10u
    },
    {
        0x016F8Fu, 0x016F92u, 10u
    },
    {
        0x016FE0u, 0x016FE3u, 94u
    },
    {
        0x016FE4u, 0x016FE4u, 80u
    },
    {
        0x016FF0u, 0x016FF1u, 74u
    },
    {
        0x016FF2u, 0x016FF3u, 94u
    },
    {
        0x016FF4u, 0x016FF6u, 86u
    },
    {
        0x017000u, 0x018AFFu, 86u
    },
    {
        0x018B00u, 0x018CD5u, 64u
    },
    {
        0x018CFFu, 0x018CFFu, 64u
    },
    {
        0x018D00u, 0x018D1Eu, 86u
    },
    {
        0x018D80u, 0x018DF2u, 86u
    },
    {
        0x01AFF0u, 0x01AFF3u, 64u
    },
    {
        0x01AFF5u, 0x01AFFBu, 64u
    },
    {
        0x01AFFDu, 0x01AFFEu, 64u
    },
    {
        0x01B000u, 0x01B122u, 86u
    },
    {
        0x01B132u, 0x01B132u, 94u
    },
    {
        0x01B150u, 0x01B152u, 94u
    },
    {
        0x01B155u, 0x01B155u, 94u
    },
    {
        0x01B164u, 0x01B167u, 94u
    },
    {
        0x01B170u, 0x01B2FBu, 86u
    },
    {
        0x01BC9Du, 0x01BC9Eu, 10u
    },
    {
        0x01BC9Fu, 0x01BC9Fu, 5u
    },
    {
        0x01BCA0u, 0x01BCA3u, 10u
    },
    {
        0x01CCF0u, 0x01CCF9u, 31u
    },
    {
        0x01CF00u, 0x01CF2Du, 10u
    },
    {
        0x01CF30u, 0x01CF46u, 10u
    },
    {
        0x01D165u, 0x01D169u, 10u
    },
    {
        0x01D16Du, 0x01D182u, 10u
    },
    {
        0x01D185u, 0x01D18Bu, 10u
    },
    {
        0x01D1AAu, 0x01D1ADu, 10u
    },
    {
        0x01D242u, 0x01D244u, 10u
    },
    {
        0x01D300u, 0x01D356u, 64u
    },
    {
        0x01D360u, 0x01D376u, 64u
    },
    {
        0x01D7CEu, 0x01D7FFu, 31u
    },
    {
        0x01DA00u, 0x01DA36u, 10u
    },
    {
        0x01DA3Bu, 0x01DA6Cu, 10u
    },
    {
        0x01DA75u, 0x01DA75u, 10u
    },
    {
        0x01DA84u, 0x01DA84u, 10u
    },
    {
        0x01DA87u, 0x01DA8Au, 5u
    },
    {
        0x01DA9Bu, 0x01DA9Fu, 10u
    },
    {
        0x01DAA1u, 0x01DAAFu, 10u
    },
    {
        0x01E000u, 0x01E006u, 10u
    },
    {
        0x01E008u, 0x01E018u, 10u
    },
    {
        0x01E01Bu, 0x01E021u, 10u
    },
    {
        0x01E023u, 0x01E024u, 10u
    },
    {
        0x01E026u, 0x01E02Au, 10u
    },
    {
        0x01E08Fu, 0x01E08Fu, 10u
    },
    {
        0x01E130u, 0x01E136u, 10u
    },
    {
        0x01E140u, 0x01E149u, 31u
    },
    {
        0x01E2AEu, 0x01E2AEu, 10u
    },
    {
        0x01E2ECu, 0x01E2EFu, 10u
    },
    {
        0x01E2F0u, 0x01E2F9u, 31u
    },
    {
        0x01E2FFu, 0x01E2FFu, 34u
    },
    {
        0x01E4ECu, 0x01E4EFu, 10u
    },
    {
        0x01E4F0u, 0x01E4F9u, 31u
    },
    {
        0x01E5EEu, 0x01E5EFu, 10u
    },
    {
        0x01E5F1u, 0x01E5FAu, 31u
    },
    {
        0x01E6E3u, 0x01E6E3u, 10u
    },
    {
        0x01E6E6u, 0x01E6E6u, 10u
    },
    {
        0x01E6EEu, 0x01E6EFu, 10u
    },
    {
        0x01E6F5u, 0x01E6F5u, 10u
    },
    {
        0x01E8D0u, 0x01E8D6u, 10u
    },
    {
        0x01E944u, 0x01E94Au, 10u
    },
    {
        0x01E950u, 0x01E959u, 31u
    },
    {
        0x01E95Eu, 0x01E95Fu, 32u
    },
    {
        0x01ECACu, 0x01ECACu, 33u
    },
    {
        0x01ECB0u, 0x01ECB0u, 33u
    },
    {
        0x01F000u, 0x01F003u, 22u
    },
    {
        0x01F004u, 0x01F004u, 86u
    },
    {
        0x01F005u, 0x01F02Bu, 22u
    },
    {
        0x01F02Cu, 0x01F02Fu, 534u
    },
    {
        0x01F030u, 0x01F093u, 22u
    },
    {
        0x01F094u, 0x01F09Fu, 534u
    },
    {
        0x01F0A0u, 0x01F0AEu, 22u
    },
    {
        0x01F0AFu, 0x01F0B0u, 534u
    },
    {
        0x01F0B1u, 0x01F0BFu, 22u
    },
    {
        0x01F0C0u, 0x01F0C0u, 534u
    },
    {
        0x01F0C1u, 0x01F0CEu, 22u
    },
    {
        0x01F0CFu, 0x01F0CFu, 86u
    },
    {
        0x01F0D0u, 0x01F0D0u, 534u
    },
    {
        0x01F0D1u, 0x01F0F5u, 22u
    },
    {
        0x01F0F6u, 0x01F0FFu, 534u
    },
    {
        0x01F18Eu, 0x01F18Eu, 64u
    },
    {
        0x01F191u, 0x01F19Au, 64u
    },
    {
        0x01F1AEu, 0x01F1E5u, 534u
    },
    {
        0x01F1E6u, 0x01F1FFu, 36u
    },
    {
        0x01F200u, 0x01F202u, 86u
    },
    {
        0x01F203u, 0x01F20Fu, 534u
    },
    {
        0x01F210u, 0x01F23Bu, 86u
    },
    {
        0x01F23Cu, 0x01F23Fu, 534u
    },
    {
        0x01F240u, 0x01F248u, 86u
    },
    {
        0x01F249u, 0x01F24Fu, 534u
    },
    {
        0x01F250u, 0x01F251u, 86u
    },
    {
        0x01F252u, 0x01F25Fu, 534u
    },
    {
        0x01F260u, 0x01F265u, 86u
    },
    {
        0x01F266u, 0x01F2FFu, 534u
    },
    {
        0x01F300u, 0x01F320u, 86u
    },
    {
        0x01F321u, 0x01F32Cu, 22u
    },
    {
        0x01F32Du, 0x01F335u, 86u
    },
    {
        0x01F336u, 0x01F336u, 22u
    },
    {
        0x01F337u, 0x01F37Cu, 86u
    },
    {
        0x01F37Du, 0x01F37Du, 22u
    },
    {
        0x01F37Eu, 0x01F384u, 86u
    },
    {
        0x01F385u, 0x01F385u, 77u
    },
    {
        0x01F386u, 0x01F393u, 86u
    },
    {
        0x01F394u, 0x01F39Bu, 22u
    },
    {
        0x01F39Eu, 0x01F39Fu, 22u
    },
    {
        0x01F3A0u, 0x01F3B4u, 86u
    },
    {
        0x01F3B5u, 0x01F3B6u, 64u
    },
    {
        0x01F3B7u, 0x01F3BBu, 86u
    },
    {
        0x01F3BCu, 0x01F3BCu, 64u
    },
    {
        0x01F3BDu, 0x01F3C1u, 86u
    },
    {
        0x01F3C2u, 0x01F3C4u, 77u
    },
    {
        0x01F3C5u, 0x01F3C6u, 86u
    },
    {
        0x01F3C7u, 0x01F3C7u, 77u
    },
    {
        0x01F3C8u, 0x01F3C9u, 86u
    },
    {
        0x01F3CAu, 0x01F3CAu, 77u
    },
    {
        0x01F3CBu, 0x01F3CCu, 13u
    },
    {
        0x01F3CDu, 0x01F3CEu, 22u
    },
    {
        0x01F3CFu, 0x01F3D3u, 86u
    },
    {
        0x01F3D4u, 0x01F3DFu, 22u
    },
    {
        0x01F3E0u, 0x01F3F0u, 86u
    },
    {
        0x01F3F1u, 0x01F3F3u, 22u
    },
    {
        0x01F3F4u, 0x01F3F4u, 86u
    },
    {
        0x01F3F5u, 0x01F3F7u, 22u
    },
    {
        0x01F3F8u, 0x01F3FAu, 86u
    },
    {
        0x01F3FBu, 0x01F3FFu, 78u
    },
    {
        0x01F400u, 0x01F43Eu, 86u
    },
    {
        0x01F43Fu, 0x01F43Fu, 22u
    },
    {
        0x01F440u, 0x01F440u, 86u
    },
    {
        0x01F441u, 0x01F441u, 22u
    },
    {
        0x01F442u, 0x01F443u, 77u
    },
    {
        0x01F444u, 0x01F445u, 86u
    },
    {
        0x01F446u, 0x01F450u, 77u
    },
    {
        0x01F451u, 0x01F465u, 86u
    },
    {
        0x01F466u, 0x01F478u, 77u
    },
    {
        0x01F479u, 0x01F47Bu, 86u
    },
    {
        0x01F47Cu, 0x01F47Cu, 77u
    },
    {
        0x01F47Du, 0x01F480u, 86u
    },
    {
        0x01F481u, 0x01F483u, 77u
    },
    {
        0x01F484u, 0x01F484u, 86u
    },
    {
        0x01F485u, 0x01F487u, 77u
    },
    {
        0x01F488u, 0x01F48Eu, 86u
    },
    {
        0x01F48Fu, 0x01F48Fu, 77u
    },
    {
        0x01F490u, 0x01F490u, 86u
    },
    {
        0x01F491u, 0x01F491u, 77u
    },
    {
        0x01F492u, 0x01F49Fu, 86u
    },
    {
        0x01F4A0u, 0x01F4A0u, 64u
    },
    {
        0x01F4A1u, 0x01F4A1u, 86u
    },
    {
        0x01F4A2u, 0x01F4A2u, 64u
    },
    {
        0x01F4A3u, 0x01F4A3u, 86u
    },
    {
        0x01F4A4u, 0x01F4A4u, 64u
    },
    {
        0x01F4A5u, 0x01F4A9u, 86u
    },
    {
        0x01F4AAu, 0x01F4AAu, 77u
    },
    {
        0x01F4ABu, 0x01F4AEu, 86u
    },
    {
        0x01F4AFu, 0x01F4AFu, 64u
    },
    {
        0x01F4B0u, 0x01F4B0u, 86u
    },
    {
        0x01F4B1u, 0x01F4B2u, 64u
    },
    {
        0x01F4B3u, 0x01F4FCu, 86u
    },
    {
        0x01F4FDu, 0x01F4FEu, 22u
    },
    {
        0x01F4FFu, 0x01F4FFu, 86u
    },
    {
        0x01F500u, 0x01F506u, 64u
    },
    {
        0x01F507u, 0x01F516u, 86u
    },
    {
        0x01F517u, 0x01F524u, 64u
    },
    {
        0x01F525u, 0x01F531u, 86u
    },
    {
        0x01F532u, 0x01F53Du, 64u
    },
    {
        0x01F54Au, 0x01F54Au, 22u
    },
    {
        0x01F54Bu, 0x01F54Eu, 86u
    },
    {
        0x01F54Fu, 0x01F54Fu, 22u
    },
    {
        0x01F550u, 0x01F567u, 86u
    },
    {
        0x01F568u, 0x01F573u, 22u
    },
    {
        0x01F574u, 0x01F575u, 13u
    },
    {
        0x01F576u, 0x01F579u, 22u
    },
    {
        0x01F57Au, 0x01F57Au, 77u
    },
    {
        0x01F57Bu, 0x01F58Fu, 22u
    },
    {
        0x01F590u, 0x01F590u, 13u
    },
    {
        0x01F591u, 0x01F594u, 22u
    },
    {
        0x01F595u, 0x01F596u, 77u
    },
    {
        0x01F597u, 0x01F5A3u, 22u
    },
    {
        0x01F5A4u, 0x01F5A4u, 86u
    },
    {
        0x01F5A5u, 0x01F5D3u, 22u
    },
    {
        0x01F5DCu, 0x01F5F3u, 22u
    },
    {
        0x01F5FAu, 0x01F5FAu, 22u
    },
    {
        0x01F5FBu, 0x01F644u, 86u
    },
    {
        0x01F645u, 0x01F647u, 77u
    },
    {
        0x01F648u, 0x01F64Au, 86u
    },
    {
        0x01F64Bu, 0x01F64Fu, 77u
    },
    {
        0x01F676u, 0x01F678u, 35u
    },
    {
        0x01F679u, 0x01F67Bu, 30u
    },
    {
        0x01F680u, 0x01F6A2u, 86u
    },
    {
        0x01F6A3u, 0x01F6A3u, 77u
    },
    {
        0x01F6A4u, 0x01F6B3u, 86u
    },
    {
        0x01F6B4u, 0x01F6B6u, 77u
    },
    {
        0x01F6B7u, 0x01F6BFu, 86u
    },
    {
        0x01F6C0u, 0x01F6C0u, 77u
    },
    {
        0x01F6C1u, 0x01F6C5u, 86u
    },
    {
        0x01F6C6u, 0x01F6CBu, 22u
    },
    {
        0x01F6CCu, 0x01F6CCu, 77u
    },
    {
        0x01F6CDu, 0x01F6CFu, 22u
    },
    {
        0x01F6D0u, 0x01F6D2u, 86u
    },
    {
        0x01F6D3u, 0x01F6D4u, 22u
    },
    {
        0x01F6D5u, 0x01F6D8u, 86u
    },
    {
        0x01F6D9u, 0x01F6DBu, 534u
    },
    {
        0x01F6DCu, 0x01F6DFu, 86u
    },
    {
        0x01F6E0u, 0x01F6EAu, 22u
    },
    {
        0x01F6EBu, 0x01F6ECu, 86u
    },
    {
        0x01F6EDu, 0x01F6EFu, 534u
    },
    {
        0x01F6F0u, 0x01F6F3u, 22u
    },
    {
        0x01F6F4u, 0x01F6FCu, 86u
    },
    {
        0x01F6FDu, 0x01F6FFu, 534u
    },
    {
        0x01F774u, 0x01F776u, 22u
    },
    {
        0x01F77Bu, 0x01F77Fu, 22u
    },
    {
        0x01F7D5u, 0x01F7D9u, 22u
    },
    {
        0x01F7DAu, 0x01F7DFu, 534u
    },
    {
        0x01F7E0u, 0x01F7EBu, 86u
    },
    {
        0x01F7ECu, 0x01F7EFu, 534u
    },
    {
        0x01F7F0u, 0x01F7F0u, 86u
    },
    {
        0x01F7F1u, 0x01F7FFu, 534u
    },
    {
        0x01F80Cu, 0x01F80Fu, 512u
    },
    {
        0x01F848u, 0x01F84Fu, 512u
    },
    {
        0x01F85Au, 0x01F85Fu, 512u
    },
    {
        0x01F888u, 0x01F88Fu, 512u
    },
    {
        0x01F8AEu, 0x01F8AFu, 512u
    },
    {
        0x01F8BCu, 0x01F8BFu, 512u
    },
    {
        0x01F8C2u, 0x01F8CFu, 512u
    },
    {
        0x01F8D9u, 0x01F8FFu, 512u
    },
    {
        0x01F90Cu, 0x01F90Cu, 77u
    },
    {
        0x01F90Du, 0x01F90Eu, 86u
    },
    {
        0x01F90Fu, 0x01F90Fu, 77u
    },
    {
        0x01F910u, 0x01F917u, 86u
    },
    {
        0x01F918u, 0x01F91Fu, 77u
    },
    {
        0x01F920u, 0x01F925u, 86u
    },
    {
        0x01F926u, 0x01F926u, 77u
    },
    {
        0x01F927u, 0x01F92Fu, 86u
    },
    {
        0x01F930u, 0x01F939u, 77u
    },
    {
        0x01F93Au, 0x01F93Au, 86u
    },
    {
        0x01F93Bu, 0x01F93Bu, 22u
    },
    {
        0x01F93Cu, 0x01F93Eu, 77u
    },
    {
        0x01F93Fu, 0x01F945u, 86u
    },
    {
        0x01F946u, 0x01F946u, 22u
    },
    {
        0x01F947u, 0x01F976u, 86u
    },
    {
        0x01F977u, 0x01F977u, 77u
    },
    {
        0x01F978u, 0x01F9B4u, 86u
    },
    {
        0x01F9B5u, 0x01F9B6u, 77u
    },
    {
        0x01F9B7u, 0x01F9B7u, 86u
    },
    {
        0x01F9B8u, 0x01F9B9u, 77u
    },
    {
        0x01F9BAu, 0x01F9BAu, 86u
    },
    {
        0x01F9BBu, 0x01F9BBu, 77u
    },
    {
        0x01F9BCu, 0x01F9CCu, 86u
    },
    {
        0x01F9CDu, 0x01F9CFu, 77u
    },
    {
        0x01F9D0u, 0x01F9D0u, 86u
    },
    {
        0x01F9D1u, 0x01F9DDu, 77u
    },
    {
        0x01F9DEu, 0x01F9FFu, 86u
    },
    {
        0x01FA58u, 0x01FA5Fu, 534u
    },
    {
        0x01FA60u, 0x01FA6Du, 22u
    },
    {
        0x01FA6Eu, 0x01FA6Fu, 534u
    },
    {
        0x01FA70u, 0x01FA7Cu, 86u
    },
    {
        0x01FA7Du, 0x01FA7Fu, 534u
    },
    {
        0x01FA80u, 0x01FA8Au, 86u
    },
    {
        0x01FA8Bu, 0x01FA8Du, 534u
    },
    {
        0x01FA8Eu, 0x01FAC2u, 86u
    },
    {
        0x01FAC3u, 0x01FAC5u, 77u
    },
    {
        0x01FAC6u, 0x01FAC6u, 86u
    },
    {
        0x01FAC7u, 0x01FAC7u, 534u
    },
    {
        0x01FAC8u, 0x01FAC8u, 86u
    },
    {
        0x01FAC9u, 0x01FACCu, 534u
    },
    {
        0x01FACDu, 0x01FADCu, 86u
    },
    {
        0x01FADDu, 0x01FADEu, 534u
    },
    {
        0x01FADFu, 0x01FAEAu, 86u
    },
    {
        0x01FAEBu, 0x01FAEEu, 534u
    },
    {
        0x01FAEFu, 0x01FAEFu, 86u
    },
    {
        0x01FAF0u, 0x01FAF8u, 77u
    },
    {
        0x01FAF9u, 0x01FAFFu, 534u
    },
    {
        0x01FBF0u, 0x01FBF9u, 31u
    },
    {
        0x01FC00u, 0x01FFFDu, 534u
    },
    {
        0x020000u, 0x02FFFDu, 86u
    },
    {
        0x030000u, 0x03FFFDu, 86u
    },
    {
        0x0E0001u, 0x0E0001u, 10u
    },
    {
        0x0E0020u, 0x0E007Fu, 10u
    },
    {
        0x0E0100u, 0x0E01EFu, 10u
    },
};
// clang-format on
#endif
