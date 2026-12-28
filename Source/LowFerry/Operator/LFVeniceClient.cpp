#include "Operator/LFVeniceClient.h"

#include "LowFerry.h"
#include "Operator/LFVeniceWire.h"

#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Modules/ModuleManager.h"

namespace LFVeniceClientPrivate
{
	/** Why a request that never got an answer failed, in words fit for a log. Never anything from the request itself. */
	FString TransportReason(EHttpFailureReason Reason)
	{
		switch (Reason)
		{
		case EHttpFailureReason::TimedOut:
			return TEXT("timed out");
		case EHttpFailureReason::ConnectionError:
			return TEXT("could not connect");
		case EHttpFailureReason::Cancelled:
			return TEXT("cancelled");
		default:
			return FString::Printf(TEXT("no answer (%s)"), LexToString(Reason));
		}
	}
}

void FLFVeniceClient::Configure(const FString& InBaseUrl, const FString& InKey, const FString& InModel)
{
	BaseUrl = InBaseUrl.TrimStartAndEnd();
	while (BaseUrl.RemoveFromEnd(TEXT("/")))
	{
	}
	Key = InKey.TrimStartAndEnd();
	Model = InModel.TrimStartAndEnd();

	// The key is only ever sent encrypted, or to this machine. Otherwise it is dropped here.
	if (!Key.IsEmpty() && !LFVeniceWire::IsSafeBaseUrl(BaseUrl))
	{
		UE_LOG(LogLowFerry, Warning, TEXT("Operator: the base URL %s was refused (it must be https, or http on this machine), so the key will not be sent and the call will use written lines."), *BaseUrl);
		Key.Reset();
	}
}

void FLFVeniceClient::Ask(const TArray<FLFChatMessage>& Messages, const TArray<ELFOperatorMove>& Allowed, float TimeoutSeconds, FDone Done)
{
	// Done may let go of the last outside reference to this client; keep it alive until Ask returns.
	const TSharedRef<FLFVeniceClient> KeepAlive = AsShared();

	Cancel();
	const int32 MyTicket = ++Ticket;

	if (!IsConfigured())
	{
		UE_LOG(LogLowFerry, Log, TEXT("Operator: not asked, no key is set"));
		if (Done)
		{
			Done(false, ELFOperatorMove::Ask, FString(), TEXT("no key is set"));
		}
		return;
	}

	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> NewRequest = FHttpModule::Get().CreateRequest();
	NewRequest->SetURL(BaseUrl + TEXT("/chat/completions"));
	NewRequest->SetVerb(TEXT("POST"));
	NewRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	NewRequest->SetHeader(TEXT("Accept"), TEXT("application/json"));
	// The only place the key goes.
	NewRequest->SetHeader(TEXT("Authorization"), FString(TEXT("Bearer ")) + Key);
	NewRequest->SetContentAsString(LFVeniceWire::BuildRequestBody(Model, Messages, Allowed));
	// Seconds, for the whole request.
	NewRequest->SetTimeout(TimeoutSeconds);

	const TWeakPtr<FLFVeniceClient> WeakSelf = AsWeak();
	const double StartedAt = FPlatformTime::Seconds();

	// Runs on the game thread. It may run after this client is gone, or after a newer Ask or a
	// Cancel has made it stale: either way it then does nothing.
	NewRequest->OnProcessRequestComplete().BindLambda(
		[WeakSelf, MyTicket, StartedAt, Done](FHttpRequestPtr CompletedRequest, FHttpResponsePtr Response, bool bSucceeded)
		{
			const TSharedPtr<FLFVeniceClient> Self = WeakSelf.Pin();
			if (!Self.IsValid() || Self->Ticket != MyTicket)
			{
				return;
			}
			Self->bWaiting = false;
			Self->Request.Reset();

			const int32 Millis = static_cast<int32>((FPlatformTime::Seconds() - StartedAt) * 1000.0 + 0.5);
			int32 Status = 0;
			bool bOk = false;
			ELFOperatorMove Move = ELFOperatorMove::Ask;
			FString Line;
			FString WhyNot;

			if (!bSucceeded || !Response.IsValid())
			{
				const EHttpFailureReason Reason = CompletedRequest.IsValid() ? CompletedRequest->GetFailureReason() : EHttpFailureReason::Other;
				WhyNot = LFVeniceClientPrivate::TransportReason(Reason);
				if (Response.IsValid())
				{
					Status = Response->GetResponseCode();
				}
			}
			else
			{
				Status = Response->GetResponseCode();
				if (Status < 200 || Status >= 300)
				{
					WhyNot = FString::Printf(TEXT("http %d"), Status);

					// What the service said about it. Should it ever repeat the key, the key still goes nowhere.
					FString Said = LFVeniceWire::ErrorMessage(Response->GetContentAsString());
					if (!Self->Key.IsEmpty())
					{
						Said.ReplaceInline(*Self->Key, TEXT("[key]"), ESearchCase::CaseSensitive);
					}
					if (!Said.IsEmpty())
					{
						WhyNot += TEXT(": ") + Said;
					}
				}
				else
				{
					bOk = LFVeniceWire::ParseReply(Response->GetContentAsString(), Move, Line, WhyNot);
				}
			}

			// Status, time and verdict only: never the key, a header, the request body or a whole response body.
			if (bOk)
			{
				UE_LOG(LogLowFerry, Log, TEXT("Operator: http %d, %d ms, ok"), Status, Millis);
			}
			else
			{
				UE_LOG(LogLowFerry, Warning, TEXT("Operator: the request got no usable answer: http %d, %d ms, %s"), Status, Millis, *WhyNot);
			}

			if (Done)
			{
				Done(bOk, Move, Line, WhyNot);
			}
		});

	Request = NewRequest;
	bWaiting = true;

	if (!NewRequest->ProcessRequest())
	{
		// Refused before anything was sent. The engine normally runs the completion above
		// before returning; if it did not, this turn is finished here, once.
		if (Ticket == MyTicket && bWaiting)
		{
			++Ticket;
			bWaiting = false;
			Request.Reset();
			NewRequest->OnProcessRequestComplete().Unbind();

			UE_LOG(LogLowFerry, Log, TEXT("Operator: http 0, 0 ms, the request could not be started"));
			if (Done)
			{
				Done(false, ELFOperatorMove::Ask, FString(), TEXT("the request could not be started"));
			}
		}
	}
}

void FLFVeniceClient::Cancel()
{
	++Ticket;
	bWaiting = false;

	if (!Request.IsValid())
	{
		return;
	}

	const TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> Old = Request;
	Request.Reset();

	// Its Done must never run: take the completion off before stopping the request.
	Old->OnProcessRequestComplete().Unbind();
	if (Old->GetStatus() == EHttpRequestStatus::Processing && FModuleManager::Get().IsModuleLoaded(TEXT("HTTP")))
	{
		Old->CancelRequest();
	}
}
