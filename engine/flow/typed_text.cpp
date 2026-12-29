#include "flow/typed_text.h"

#include "flow/keys.h"

namespace gruntz {

std::string typed_text(const std::vector<int>& keys, bool shift) {
    std::string text;
    for (const int k : keys) {
        if (k >= '0' && k <= '9')
            text += char(k);
        else if (k >= 'A' && k <= 'Z')
            text += char(shift ? k : k - 'A' + 'a');
        else if (k >= key::Num0 && k <= key::Num9)
            text += char('0' + (k - key::Num0));
        else if (k == key::kPeriod)  // with shift ':' on a German keyboard
            text += shift ? ':' : '.';
        else if (k == key::kSemicolon && shift)  // ':' on a US keyboard
            text += ':';
        else if (k == key::NumDecimal)
            text += '.';
        else if (k == key::Minus || k == key::NumSubtract)
            text += '-';
        else if (k == key::Space)
            text += ' ';
    }
    return text;
}

}  // namespace gruntz
