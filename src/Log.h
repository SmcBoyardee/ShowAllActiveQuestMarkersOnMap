#pragma once

// The mod's log file. The library can make one too, but then the game doesn't start if the path of
// the player's Documents folder has a letter that Windows' own language doesn't, or if the file
// can't be written. Here any path is fine, and without a log the mod still works.

#include <spdlog/sinks/base_sink.h>
#include <spdlog/spdlog.h>

#include "REX/W32/OLE32.h"
#include "REX/W32/SHELL32.h"

namespace Log
{
	class File final : public spdlog::sinks::base_sink<std::mutex>
	{
	public:
		explicit File(const std::filesystem::path& a_path) :
			file{ a_path, std::ios::binary }
		{}

	private:
		void sink_it_(const spdlog::details::log_msg& a_message) override
		{
			spdlog::memory_buf_t line;
			formatter_->format(a_message, line);
			file.write(line.data(), static_cast<std::streamsize>(line.size()));
		}

		void flush_() override { file.flush(); }

		std::ofstream file;
	};

	// Next to OBSE64's own: Documents\My Games\<the game's folder>\OBSE\Logs
	inline std::filesystem::path Folder(std::string_view a_game)
	{
		wchar_t*   documents = nullptr;
		const auto result = REX::W32::SHGetKnownFolderPath(REX::W32::FOLDERID_Documents, REX::W32::KF_FLAG_DEFAULT, nullptr, &documents);
		const std::unique_ptr<wchar_t[], decltype(&REX::W32::CoTaskMemFree)> owner{ documents, REX::W32::CoTaskMemFree };
		return result == 0 && documents ? std::filesystem::path{ documents } / L"My Games" / a_game / L"OBSE" / L"Logs" : std::filesystem::path{};
	}

	inline void Open(std::string_view a_game) noexcept
	{
		try {
#ifndef NDEBUG
			constexpr auto level = spdlog::level::debug;
#else
			constexpr auto level = spdlog::level::info;
#endif
			auto logger = std::make_shared<spdlog::logger>("global");
			if (const auto folder = Folder(a_game); !folder.empty()) {
				std::error_code error;  // the file can't be opened either then, and that's fine
				std::filesystem::create_directories(folder, error);
				logger->sinks().push_back(std::make_shared<File>(folder / L"ShowAllActiveQuestMarkersOnMap.log"));
			}
			logger->set_level(level);
			logger->flush_on(level);
			logger->set_pattern("[%T.%e] [%=5t] [%L] %v");
			spdlog::set_default_logger(std::move(logger));
		} catch (...) {
			// then there's no log
		}
	}
}
