
#pragma once
#include "helpers.h"
#include "message-builder.h"

namespace Monitor {
	class ConnectionManagerBase {
	private:
		std::mutex pipeMutex;
		bool hadError;

		// A large message was cut off part way, nothing more can be sent
		bool isPipeBroken;

	public:
		ConnectionManagerBase()
			: pipeMutex(),
			  hadError(false),
			  isPipeBroken(false) {
			DebugTrace("ConnectionManagerBase::ConnectionManagerBase");
		}

		void Initialize(int32_t traceProcessId, int32_t traceChildId) {
			DebugTrace("ConnectionManagerBase::Initialize");
			{
				auto lock = std::lock_guard<std::mutex>(pipeMutex);
				Connect(traceProcessId, traceChildId);
			}

			// Notify that we are connected
			Message message;
			message.Type = MessageType::Initialize;
			message.ContentSize = 0;
			WriteMessage(message);
		}

		void Shutdown() {
			DebugTrace("ConnectionManagerBase::Shutdown");
			auto lock = std::lock_guard<std::mutex>(pipeMutex);
			Message message;
			message.Type = MessageType::Shutdown;
			message.ContentSize = 0;
			MessageBuilder::AppendValue(message, hadError);
			if (!isPipeBroken && !TryUnsafeWriteMessage(message)) {
				// Not much we can do at the end...
				hadError = true;
			}

			Disconnect();
		}

		/// <summary>
		/// Send content that does not fit in one Message as a run of Part messages,
		/// ending with a message of the real type. The lock is held throughout so
		/// the parts are not mixed with messages of other threads.
		/// </summary>
		void WriteLargeMessage(MessageType type, const uint8_t *content, size_t size) {
			auto lock = std::lock_guard<std::mutex>(pipeMutex);
			Message part;
			size_t offset = 0;
			auto isDone = isPipeBroken;
			while (!isDone) {
				auto remaining = size - offset;
				auto isLast = remaining <= sizeof(part.Content);
				auto partSize = isLast ? remaining : sizeof(part.Content);
				part.Type = isLast ? type : MessageType::Part;
				part.ContentSize = static_cast<uint32_t>(partSize);
				std::copy(content + offset, content + offset + partSize, part.Content);
				if (TryUnsafeWriteMessage(part)) {
					offset += partSize;
					isDone = isLast;
				} else {
					// The host would join the parts it has to the next message
					hadError = true;
					isPipeBroken = offset > 0;
					isDone = true;
				}
			}
		}

		void WriteMessage(const Message &message) {
			auto lock = std::lock_guard<std::mutex>(pipeMutex);
			if (!isPipeBroken && !TryUnsafeWriteMessage(message)) {
				// Save the failure for the final response
				hadError = true;
			}
		}

#ifdef TRACE_DETOUR_CLIENT
		void DebugError(std::string_view message, uint32_t value) {
			std::cout << "DETOUR-CLIENT-ERROR: " << message << " " << value << std::endl;
		}

		void DebugError(std::string_view message) {
			std::cout << "DETOUR-CLIENT-ERROR: " << message << std::endl;
		}
#else
		void DebugError(std::string_view /*message*/, uint32_t /*value*/) {
		}

		void DebugError(std::string_view /*message*/) {
		}
#endif

#ifdef TRACE_DETOUR_CLIENT
		template <typename... Args>
		static void DebugTrace(std::string_view message, Args &&...args) {
			auto result = std::vformat(message, std::make_format_args(args...));
			std::cout << "DETOUR-CLIENT: " << result << std::endl;
		}
#else
		template <typename... Args> static void DebugTrace(std::string_view, Args &&...) {
			// NO-OP
		}
#endif

	protected:
		virtual void Connect(int32_t traceProcessId, int32_t traceChildId) = 0;
		virtual void Disconnect() = 0;
		virtual bool TryUnsafeWriteMessage(const Message &message) = 0;
	};
}
