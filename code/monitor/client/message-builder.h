#pragma once

namespace Monitor {
	class MessageBuilder {
	public:
		static void AppendValue(Message &message, const char *value) {
			if (value != nullptr) {
				auto stringValue = std::string_view(value);
				auto startIndex = message.ContentSize;
				auto size = stringValue.size() + 1;
				if (size > sizeof(message.Content) - message.ContentSize) {
					throw std::runtime_error("Message content too long for const char* value");
				}

				message.ContentSize += static_cast<uint32_t>(size);
				stringValue.copy(
					reinterpret_cast<char *>(message.Content + startIndex), stringValue.size());
				message.Content[message.ContentSize - 1] = 0;
			} else {
				AppendValue(message, "");
			}
		}

		static void AppendValue(Message &message, int value) {
			auto startIndex = message.ContentSize;
			if (sizeof(int) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for int value");
			}

			message.ContentSize += sizeof(int);

			*reinterpret_cast<int *>(message.Content + startIndex) = value;
		}
	};
}
