#pragma once

#include "CoreMinimal.h"
#include "Rules/LFOperatorRules.h"
#include "Rules/LFTypes.h"

/**
 * Asks Venice AI for one turn of the Operator. One request at a time.
 *
 * The key travels only in the Authorization header. It is never logged, and neither is
 * the request body or a whole response body. What is logged: the HTTP status, the time
 * taken and the reason for a failure, which for a request the service turned down is the
 * service's own error message.
 */
class FLFVeniceClient : public TSharedFromThis<FLFVeniceClient>
{
public:
	using FDone = TFunction<void(bool bOk, ELFOperatorMove Move, const FString& Line, const FString& WhyNot)>;

	/**
	 * BaseUrl has no trailing slash, e.g. "https://api.venice.ai/api/v1". A base URL that
	 * LFVeniceWire::IsSafeBaseUrl refuses (plain http to another machine) leaves the client
	 * unconfigured, so the key is never sent there.
	 */
	void Configure(const FString& InBaseUrl, const FString& InKey, const FString& InModel);
	bool IsConfigured() const { return !Key.IsEmpty() && !BaseUrl.IsEmpty(); }

	/**
	 * Sends one turn: POST {BaseUrl}/chat/completions with LFVeniceWire::BuildRequestBody,
	 * headers Content-Type: application/json and Authorization: Bearer <key>, and a request
	 * timeout of TimeoutSeconds. Done is called exactly once, on the game thread, unless
	 * Cancel is called first. A non-2xx status, a transport failure, a timeout or a reply
	 * LFVeniceWire::ParseReply rejects gives bOk false. A request already in flight is
	 * cancelled first.
	 */
	void Ask(const TArray<FLFChatMessage>& Messages, const TArray<ELFOperatorMove>& Allowed, float TimeoutSeconds, FDone Done);

	/** Drops the request in flight. Its Done will never be called. Safe to call at any time. */
	void Cancel();

	bool IsWaiting() const { return bWaiting; }

private:
	FString BaseUrl;
	FString Key;
	FString Model;
	/** Bumped by every Ask and Cancel; a completion whose ticket is stale is ignored. */
	int32 Ticket = 0;
	bool bWaiting = false;
	TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Request;
};
