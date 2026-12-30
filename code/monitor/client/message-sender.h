#pragma once
#include "message-builder.h"

namespace Monitor {
	/// RAII class to help with sending messages even when the internal message throws
	class MessageSender {
	private:
		Message message;

		// Holds the content once it no longer fits in one Message
		std::vector<uint8_t> largeContent;
		bool isLarge;
		bool hasFailed;

	public:
		MessageSender(MessageType type)
			: isLarge(false),
			  hasFailed(false) {
			message.Type = type;
			message.ContentSize = 0;
		}

		~MessageSender() {
			if (hasFailed) {
				message.Type = MessageType::Error;
				message.ContentSize = 0;
				MessageBuilder::AppendValue(message, "Failed to build a monitor message");
				connectionManager.WriteMessage(message);
			} else if (isLarge) {
				connectionManager.WriteLargeMessage(
					message.Type, largeContent.data(), largeContent.size());
			} else {
				connectionManager.WriteMessage(message);
			}
		}

		void AppendValue(const char *value) {
			if (value == nullptr)
				value = "";
			Append(value, std::string_view(value).size() + 1);
		}

		void AppendValue(const wchar_t *value) {
			if (value == nullptr)
				value = L"";
			Append(value, sizeof(wchar_t) * (std::wstring_view(value).size() + 1));
		}

		// The same size from a 32 bit program, the monitor does not know which one sent it.
		// The sign is kept, INVALID_HANDLE_VALUE has to stay -1.
		void AppendValue(void *value) {
			auto wideValue = static_cast<int64_t>(reinterpret_cast<intptr_t>(value));
			Append(&wideValue, sizeof(wideValue));
		}

		void AppendValue(int value) {
			Append(&value, sizeof(value));
		}

		void AppendValue(long value) {
			Append(&value, sizeof(value));
		}

		void AppendValue(unsigned int value) {
			Append(&value, sizeof(value));
		}

		void AppendValue(unsigned long value) {
			Append(&value, sizeof(value));
		}

		void AppendValue(unsigned long long value) {
			Append(&value, sizeof(value));
		}

	private:
		// Runs inside the monitored program's own calls, so it must never throw
		void Append(const void *value, size_t size) noexcept {
			try {
				auto bytes = static_cast<const uint8_t *>(value);
				if (hasFailed) {
					// Nothing more to add, the message is sent as an error
				} else if (!isLarge && size <= sizeof(message.Content) - message.ContentSize) {
					std::copy(bytes, bytes + size, message.Content + message.ContentSize);
					message.ContentSize += static_cast<uint32_t>(size);
				} else {
					if (!isLarge) {
						largeContent.reserve(message.ContentSize + size);
						largeContent.assign(message.Content, message.Content + message.ContentSize);
						isLarge = true;
					}

					largeContent.insert(largeContent.end(), bytes, bytes + size);
				}
			} catch (...) {
				hasFailed = true;
			}
		}
	};
}
