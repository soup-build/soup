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

		static void AppendValue(Message &message, const wchar_t *value) {
			if (value != nullptr) {
				auto stringValue = std::wstring_view(value);
				auto startIndex = message.ContentSize;
				auto size = 2 * (stringValue.size() + 1);
				if (size > sizeof(message.Content) - message.ContentSize) {
					throw std::runtime_error("Message content too long for const wchar_t* value");
				}

				message.ContentSize += static_cast<uint32_t>(size);
				stringValue.copy(
					reinterpret_cast<wchar_t *>(message.Content + startIndex), stringValue.size());
				message.Content[message.ContentSize - 1] = 0;
				message.Content[message.ContentSize - 2] = 0;
			} else {
				AppendValue(message, L"");
			}
		}

		static void AppendValue(Message &message, void *value) {
			auto startIndex = message.ContentSize;
			if (sizeof(void *) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for void* value");
			}

			message.ContentSize += sizeof(void *);

			*reinterpret_cast<void **>(message.Content + startIndex) = value;
		}

		static void AppendValue(Message &message, int value) {
			auto startIndex = message.ContentSize;
			if (sizeof(int) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for int value");
			}

			message.ContentSize += sizeof(int);

			*reinterpret_cast<int *>(message.Content + startIndex) = value;
		}

		static void AppendValue(Message &message, long value) {
			auto startIndex = message.ContentSize;
			if (sizeof(long) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for long value");
			}

			message.ContentSize += sizeof(long);

			*reinterpret_cast<long *>(message.Content + startIndex) = value;
		}

		static void AppendValue(Message &message, unsigned int value) {
			auto startIndex = message.ContentSize;
			if (sizeof(unsigned int) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for unsigned int value");
			}

			message.ContentSize += sizeof(unsigned int);

			*reinterpret_cast<unsigned int *>(message.Content + startIndex) = value;
		}

		static void AppendValue(Message &message, unsigned long value) {
			auto startIndex = message.ContentSize;
			if (sizeof(unsigned long) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for unsigned long value");
			}

			message.ContentSize += sizeof(unsigned long);

			*reinterpret_cast<unsigned long *>(message.Content + startIndex) = value;
		}

		static void AppendValue(Message &message, unsigned long long value) {
			auto startIndex = message.ContentSize;
			if (sizeof(unsigned long long) > sizeof(message.Content) - message.ContentSize) {
				throw std::runtime_error("Message content too long for unsigned long long value");
			}

			message.ContentSize += sizeof(unsigned long long);

			*reinterpret_cast<unsigned long long *>(message.Content + startIndex) = value;
		}
	};
}
