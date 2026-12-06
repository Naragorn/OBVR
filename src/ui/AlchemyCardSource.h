#pragma once

// Where the card's content comes from (ui/AlchemyCard.h): the bench's view
// (game/AlchemyBenchView.h) or, while the bench does not feed it, the
// stand-in of Debug.AlchemyCardTest (its ingredients as if they lay in the
// nearest mortar's bowl); and the card's words and icons for it, built only
// when the content changes.

#include "core/Types.h"
#include "game/AlchemyBenchView.h"
#include "ui/AlchemyCardPainter.h"

namespace obvr::ui::alchemy_card {

// The view to show this frame: the bench's when it is up, else the stand-in
// (found once a second, the nearest mortar of the player's cell within 3 m),
// else a default one (up false). The stand-in's revision changes with its
// ingredients and its mortar.
const game::AlchemyBenchView& SourceView(float seconds);

// The words and icons for a view: the prediction for its ingredients in its
// mortar (the reference's base form) at the player's skill now. False when
// nothing could be predicted (no mortar, the code not as read); `view` is
// then left as it was. `predictMicroseconds` is what the prediction and the
// words took, the icons' loading apart in `iconMicroseconds`.
bool BuildCardView(const game::AlchemyBenchView& bench, AlchemyCardView& view, double& predictMicroseconds,
                   double& iconMicroseconds);

}  // namespace obvr::ui::alchemy_card
