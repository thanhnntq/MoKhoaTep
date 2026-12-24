#include "TitleBarRegion.h"

namespace mkt {

TitleBarRegion& GetTitleBarRegion() {
    static TitleBarRegion r;
    return r;
}

}  // namespace mkt
