// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/features/translator/implementations/yandex.h"

#include "ayu/features/translator/html_parser.h"
#include "lang/lang_text_entity.h"

#include <array>
#include <memory>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtCore/QUuid>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Ayu::Translator {
namespace {

constexpr auto kRequestTimeout = 15 * 1000;

} // namespace

YandexTranslator &YandexTranslator::Instance() {
	static const auto instance = new YandexTranslator();
	return *instance;
}

YandexTranslator::YandexTranslator(QObject *parent)
: MultiThreadTranslator(parent)
, _uuid(QUuid::createUuid().toString(QUuid::WithoutBraces).remove('-')) {
}

not_null<QNetworkAccessManager*> YandexTranslator::ensureNam() {
	if (!_nam) {
		_nam = std::make_unique<QNetworkAccessManager>();
	}
	++_activeRequests;
	return _nam.get();
}

void YandexTranslator::releaseNamIfIdle() {
	if (_activeRequests > 0 && --_activeRequests == 0) {
		if (const auto nam = _nam.release()) {
			nam->deleteLater();
		}
	}
}

QSet<QString> YandexTranslator::supportedLanguages() const {
	static constexpr auto kLanguages = std::array<const char*, 94>{
		"az", "sq", "am", "en", "ar", "hy", "af",
		"eu", "ba", "be", "bn", "my", "bg", "bs",
		"cv", "cy", "hu", "vi", "ht", "gl", "nl",
		"mrj", "el", "ka", "gu", "da", "he", "yi",
		"id", "ga", "it", "is", "es", "kk", "kn",
		"ca", "ky", "zh", "ko", "xh", "km", "lo",
		"la", "lv", "lt", "lb", "mg", "ms", "ml",
		"mt", "mk", "mi", "mr", "mhr", "mn", "de",
		"ne", "no", "pa", "pap", "fa", "pl", "pt",
		"ro", "ru", "ceb", "sr", "si", "sk", "sl",
		"sw", "su", "tg", "th", "tl", "ta", "tt",
		"te", "tr", "udm", "uz", "uk", "ur", "fi",
		"fr", "hi", "hr", "cs", "sv", "gd", "et",
		"eo", "jv", "ja",
	};
	auto languages = QSet<QString>();
	languages.reserve(int(kLanguages.size()));
	for (const auto code : kLanguages) {
		languages.insert(QString::fromLatin1(code));
	}
	return languages;
}

QPointer<QNetworkReply> YandexTranslator::startSingleTranslation(
		const MultiThreadArgs &args) {
	const auto &text = args.parsedData.text;
	const auto &toLang = args.parsedData.toLang;
	const auto onSuccess = args.onSuccess;
	const auto onFail = args.onFail;

	if (text.empty() || toLang.isEmpty()) {
		if (onFail) {
			onFail();
		}
		return nullptr;
	}

	const auto to = toLang.trimmed();

	auto url = QUrl(u"https://translate.yandex.net/api/v1/tr.json/translate"_q);
	auto query = QUrlQuery();
	query.addQueryItem(u"srv"_q, u"android"_q);
	query.addQueryItem(u"id"_q, _uuid + u"-0-0"_q);
	url.setQuery(query);

	auto request = QNetworkRequest(url);
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		u"ru.yandex.translate/21.15.4.21402814 (Xiaomi Redmi K20 Pro; Android 11)"_q);
	request.setHeader(
		QNetworkRequest::ContentTypeHeader,
		u"application/x-www-form-urlencoded"_q);

	auto postData = QUrlQuery();
	postData.addQueryItem(u"lang"_q, to);
	postData.addQueryItem(
		u"text"_q,
		ShouldWrapInHtml() ? Html::EntitiesToHtml(text) : text.text);
	const auto body = postData.toString(QUrl::FullyEncoded).toUtf8();

	const auto reply = QPointer<QNetworkReply>(ensureNam()->post(request, body));
	QObject::connect(reply, &QObject::destroyed, this, [=] {
		releaseNamIfIdle();
	});

	const auto timer = new QTimer(reply);
	timer->setSingleShot(true);
	timer->setInterval(kRequestTimeout);
	QObject::connect(timer, &QTimer::timeout, reply, [=] {
		if (reply && reply->isRunning()) {
			reply->abort();
		}
	});
	timer->start();

	QObject::connect(reply, &QNetworkReply::finished, reply, [=] {
		if (!reply) {
			return;
		}
		timer->stop();
		const auto guard = gsl::finally([&] {
			reply->deleteLater();
		});

		if (reply->error() != QNetworkReply::NoError) {
			if (onFail) {
				onFail();
			}
			return;
		}

		auto ok = false;
		const auto translated = ParseJsonPath(
			reply->readAll(),
			u"text"_q,
			&ok);
		if (!ok) {
			if (onFail) {
				onFail();
			}
		} else if (onSuccess) {
			onSuccess(ShouldWrapInHtml()
				? Html::HtmlToEntities(translated)
				: tr::marked(translated));
		}
	});

	return reply;
}

} // namespace Ayu::Translator
