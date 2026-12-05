/*
 Copyright (c) 2026 ETIB Corporation

 Permission is hereby granted, free of charge, to any person obtaining a copy of
 this software and associated documentation files (the "Software"), to deal in
 the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do
 so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#pragma once

#include "guillaume/components/interaction.hpp"
#include "utility/event/hand_pinch_event.hpp"

namespace guillaume::components
{
	/**
	 * @brief Whether an XR hand pinches while pointing at an entity, and what
	 * to call when it does.
	 *
	 * systems::HandPinch writes it in the Event phase. On each hand pinch
	 * event it casts a ray from the hand pose along its forward direction and
	 * tests it against the entity's Transform and Bound: the pinch flag
	 * becomes the result of that test, and the handler set with
	 * setOnEventHandler() is called when the ray hits. systems::Focus reads
	 * the flag to give the focus to the entity and systems::StyleState reads
	 * it as "pressed".
	 *
	 * The handler runs for every pinch sample that hits the entity, not only
	 * for the first one. Each event is a one-shot sample for that frame;
	 * HandPinchEvent carries no pressed or released state. The flag reflects
	 * only the frame of the last sample: systems::HandPinch writes it on
	 * every frame and clears it on a frame without pinch event. Start-only
	 * edge detection belongs to the callback, which can compare the current
	 * sample with the previous state it keeps, or to a future stateful
	 * event.
	 *
	 * @see systems::HandPinch, Interaction, HandPokeInteraction
	 */
	class HandPinchInteraction:
		public Interaction<utility::event::HandPinchEvent>
	{
		private:
		bool _isPinching { false };	   ///< Whether the last pinch sample hit

		public:
		/**
		 * @brief Construct a component that is not pinched and has no handler.
		 */
		HandPinchInteraction(void);

		/**
		 * @brief Default destructor.
		 */
		~HandPinchInteraction(void) = default;

		/**
		 * @brief Check whether a hand pinches the entity.
		 * @return True when the ray of the pinch event of the last frame hit
		 * the entity.
		 */
		bool isPinch(void) const;

		/**
		 * @brief Record whether a hand pinches the entity.
		 *
		 * Called by systems::HandPinch; it calls no handler. Marks the
		 * component changed only when the flag differs.
		 *
		 * @param pinching True when the ray of the pinch event of this frame
		 * hits the entity; false when it misses or no event arrived.
		 */
		void setPinching(bool pinching);
	};

}	 // namespace guillaume::components
