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
#include "utility/event/hand_poke_event.hpp"

namespace guillaume::components
{
	/**
	 * @brief Whether an XR hand pokes an entity (touches it with a finger),
	 * and what to call when it does.
	 *
	 * systems::HandPoke writes it in the Event phase. On each hand poke event
	 * it casts a ray from the poke pose along its forward direction and tests
	 * it against the entity's Transform and Bound: the poke flag becomes the
	 * result of that test, and the handler set with setOnEventHandler() is
	 * called when the ray hits. systems::Focus reads the flag to give the
	 * focus to the entity and systems::StyleState reads it as "pressed".
	 *
	 * The handler runs for every poke sample that hits the entity, not only
	 * for the first one. Each event is a one-shot sample for that frame;
	 * HandPokeEvent carries no pressed or released state. The flag reflects
	 * only the frame of the last sample: systems::HandPoke writes it on
	 * every frame and clears it on a frame without poke event. Start-only
	 * edge detection belongs to the callback, which can compare the current
	 * sample with the previous state it keeps, or to a future stateful
	 * event.
	 *
	 * @see systems::HandPoke, Interaction, HandPinchInteraction
	 */
	class HandPokeInteraction: public Interaction<utility::event::HandPokeEvent>
	{
		private:
		bool _isPoking { false };	 ///< Whether the last poke sample hit

		public:
		/**
		 * @brief Construct a component that is not poked and has no handler.
		 */
		HandPokeInteraction(void);

		/**
		 * @brief Default destructor.
		 */
		~HandPokeInteraction(void) = default;

		/**
		 * @brief Check whether a hand pokes the entity.
		 * @return True when the ray of the poke event of the last frame hit
		 * the entity.
		 */
		bool isPoke(void) const;

		/**
		 * @brief Record whether a hand pokes the entity.
		 *
		 * Called by systems::HandPoke; it calls no handler. Marks the
		 * component changed only when the flag differs.
		 *
		 * @param poking True when the ray of the poke event of this frame
		 * hits the entity; false when it misses or no event arrived.
		 */
		void setPoking(bool poking);
	};

}	 // namespace guillaume::components
