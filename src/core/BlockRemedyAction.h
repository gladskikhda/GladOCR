#pragma once

namespace gladocr {

// What the remedy does with a block of a given type (ADR 343): nothing, the
// fix protocol or the read protocol. The number is the index of the segment
// in the settings page, so the value travels to QML unchanged.
enum class BlockRemedyAction {
    Nothing = 0,
    Fix = 1,
    Read = 2,
};

inline bool isValidBlockRemedyAction(int action)
{
    return action >= static_cast<int>(BlockRemedyAction::Nothing) && action <= static_cast<int>(BlockRemedyAction::Read);
}

}  // namespace gladocr
