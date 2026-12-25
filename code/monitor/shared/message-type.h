#pragma once

namespace Monitor {
	export enum class MessageType : uint32_t {
		Initialize,
		Shutdown,
		Error,

		Detour,

		// One piece of a message that is too large for a single Message.
		// A sequence of parts will be followed by the final type.
		Part,
	};
}
