#include "view/switch_rings.h"

namespace beyond {

SwitchRing::SwitchRing(Names& names)
    : picture_(names.number("ImgIndex")), x1_(names.number("X1")), y1_(names.number("Y1")), x2_(names.number("X2")), y2_(names.number("Y2")),
      corners_{names.number("Corner_TL"), names.number("Corner_TR"), names.number("Corner_BL"), names.number("Corner_BR")},
      segments_{names.number("Segment_L"), names.number("Segment_R"), names.number("Segment_T"), names.number("Segment_B")},
      starts_{names.number("Segment_L_Y"), names.number("Segment_R_Y"), names.number("Segment_T_X"), names.number("Segment_B_X")},
      lengths_{names.number("Segment_L_H"), names.number("Segment_R_H"), names.number("Segment_T_W"), names.number("Segment_B_W")} {}

}  // namespace beyond
