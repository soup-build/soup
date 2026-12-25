#pragma once

namespace Monitor {
	export enum class MessageType : uint32_t {
		Initialize,
		Shutdown,
		Error,

		Detour,

		// One piece of a message that is too large for a single Message. The pieces
		// follow each other on the pipe, and the last one has the type of the message.
		Part,
	};
}
