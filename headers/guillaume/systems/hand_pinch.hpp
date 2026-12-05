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

#include "guillaume/systems/hand_event_system.hpp"

#include "guillaume/components/hand_pinch_interaction.hpp"

#include <utility/event/hand_pinch_event.hpp>

namespace guillaume::systems
{
	/**
	 * @brief Marks the entities an XR hand pinches (thumb and index
	 * brought together while pointing at them).
	 *
	 * Runs in the Event phase on entities that have a
	 * components::HandPinchInteraction, a Transform and a Bound. The hit
	 * test and the handler call are those of systems::HandRaySystem; this
	 * class only says that the result is written to the pinching flag of
	 * the component. An entity is therefore pinching on the frames that
	 * bring a pinch event whose hand ray hits it, and its event handler is
	 * called on each of them; a frame without pinch event clears the flag
	 * and calls no handler.
	 *
	 * Each pinch event is a one-shot sample for that frame: HandPinchEvent
	 * carries no pressed or released state. The handler therefore runs on
	 * every hit sample, not only when a pinch starts. Start-only edge
	 * detection belongs to the callback, from isPinch() and the previous
	 * state it keeps, or to a future stateful event.
	 *
	 * systems::Focus and systems::StyleState read the flag later in the
	 * same phase: a pinch focuses an entity and shows it pressed.
	 *
	 * @see components::HandPinchInteraction
	 * @see systems::HandRaySystem
	 */
	class HandPinch:
		public HandRaySystem<components::HandPinchInteraction,
							 utility::event::HandPinchEvent>
	{
		public:
		/**
		 * @brief Create the system, in the Event phase, and subscribe it to
		 * hand pinch events.
		 * @param eventBus The event bus delivering the hand pinch events.
		 */
		explicit HandPinch(event::EventBus &eventBus);

		/**
		 * @brief Destructor.
		 */
		~HandPinch(void) override;

		protected:
		/**
		 * @brief Write the pinching flag of the interaction component.
		 * @param interaction The pinch interaction component of the entity.
		 * @param engaged True when the hand ray of the pinch event of this
		 * frame hits the entity; false when it misses or no event arrived.
		 */
		void setEngaged(components::HandPinchInteraction &interaction,
						bool engaged) override;
	};

}	 // namespace guillaume::systems
