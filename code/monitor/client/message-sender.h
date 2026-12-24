#pragma once
#include "message-builder.h"

namespace Monitor {
	/// RAII class to help with sending messages even when the internal message throws
	class MessageSender {
	private:
		Message message;
		bool isTooLong;

	public:
		MessageSender(MessageType type)
			: isTooLong(false) {
			message.Type = type;
			message.ContentSize = 0;
		}

		~MessageSender() {
			if (isTooLong) {
				// Half a message cannot be read. Tell the monitor that an access went
				// unrecorded in its place.
				message.Type = MessageType::Error;
				message.ContentSize = 0;
				MessageBuilder::AppendValue(
					message,
					"A value was too long for a monitor message, an access was not recorded");
			}

			connectionManager.WriteMessage(message);
		}

		void AppendValue(const char *value) {
			Append(value);
		}

		void AppendValue(const wchar_t *value) {
			Append(value);
		}

		void AppendValue(void *value) {
			Append(value);
		}

		void AppendValue(int value) {
			Append(value);
		}

		void AppendValue(long value) {
			Append(value);
		}

		void AppendValue(unsigned int value) {
			Append(value);
		}

		void AppendValue(unsigned long value) {
			Append(value);
		}

		void AppendValue(unsigned long long value) {
			Append(value);
		}

	private:
		/// <summary>
		/// This runs inside the functions of the monitored program. A value that does
		/// not fit, such as a very long path, must not become an error that leaves
		/// such a function: nothing in the program expects it and the program ends.
		/// </summary>
		template <typename T> void Append(T value) noexcept {
			if (isTooLong)
				return;

			try {
				MessageBuilder::AppendValue(message, value);
			} catch (...) {
				isTooLong = true;
			}
		}
	};
}
