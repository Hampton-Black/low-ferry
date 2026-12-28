#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Operator/LFVeniceWire.h"
#include "Rules/LFOperatorRules.h"
#include "Rules/LFTypes.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#include <initializer_list>

namespace LFVeniceWireTestPrivate
{
	bool ReadObject(const FString& Text, TSharedPtr<FJsonObject>& OutObject)
	{
		OutObject.Reset();
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	FString WriteObject(const TSharedPtr<FJsonObject>& Object)
	{
		FString Text;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
		FJsonSerializer::Serialize(Object, Writer);
		return Text;
	}

	/** Walks nested objects by field name. Null if a step is missing or is not an object. */
	TSharedPtr<FJsonObject> Dig(const TSharedPtr<FJsonObject>& Root, std::initializer_list<const TCHAR*> Path)
	{
		TSharedPtr<FJsonObject> At = Root;
		for (const TCHAR* Name : Path)
		{
			const TSharedPtr<FJsonObject>* Next = nullptr;
			if (!At.IsValid() || !At->TryGetObjectField(Name, Next) || Next == nullptr)
			{
				return nullptr;
			}
			At = *Next;
		}
		return At;
	}

	/** The object the model is asked to write: {"move": ..., "line": ...}. */
	FString TurnText(const TCHAR* Move, const TCHAR* Line)
	{
		const TSharedPtr<FJsonObject> Turn = MakeShared<FJsonObject>();
		Turn->SetStringField(TEXT("move"), Move);
		Turn->SetStringField(TEXT("line"), Line);
		return WriteObject(Turn);
	}

	/** A whole response body in the shape the endpoint sends, around one assistant message. */
	FString BodyAround(const TSharedPtr<FJsonObject>& Message)
	{
		Message->SetStringField(TEXT("role"), TEXT("assistant"));

		const TSharedPtr<FJsonObject> Choice = MakeShared<FJsonObject>();
		Choice->SetNumberField(TEXT("index"), 0.0);
		Choice->SetObjectField(TEXT("message"), Message);
		Choice->SetStringField(TEXT("finish_reason"), TEXT("stop"));

		TArray<TSharedPtr<FJsonValue>> Choices;
		Choices.Add(MakeShared<FJsonValueObject>(Choice));

		const TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
		Root->SetStringField(TEXT("id"), TEXT("test"));
		Root->SetStringField(TEXT("object"), TEXT("chat.completion"));
		Root->SetArrayField(TEXT("choices"), Choices);
		return WriteObject(Root);
	}

	FString BodyWithContent(const FString& Content)
	{
		const TSharedPtr<FJsonObject> Message = MakeShared<FJsonObject>();
		Message->SetStringField(TEXT("content"), Content);
		return BodyAround(Message);
	}

	FString BodyWithNullContent()
	{
		const TSharedPtr<FJsonObject> Message = MakeShared<FJsonObject>();
		Message->SetField(TEXT("content"), MakeShared<FJsonValueNull>());
		return BodyAround(Message);
	}

	/** The tool-call form: content null, and the answer as the JSON text of the first call's arguments. */
	FString BodyWithToolCall(const FString& Arguments)
	{
		const TSharedPtr<FJsonObject> Function = MakeShared<FJsonObject>();
		Function->SetStringField(TEXT("name"), TEXT("operator_turn"));
		Function->SetStringField(TEXT("arguments"), Arguments);

		const TSharedPtr<FJsonObject> Call = MakeShared<FJsonObject>();
		Call->SetStringField(TEXT("id"), TEXT("call_0"));
		Call->SetStringField(TEXT("type"), TEXT("function"));
		Call->SetObjectField(TEXT("function"), Function);

		TArray<TSharedPtr<FJsonValue>> Calls;
		Calls.Add(MakeShared<FJsonValueObject>(Call));

		const TSharedPtr<FJsonObject> Message = MakeShared<FJsonObject>();
		Message->SetField(TEXT("content"), MakeShared<FJsonValueNull>());
		Message->SetArrayField(TEXT("tool_calls"), Calls);
		return BodyAround(Message);
	}

	struct FAcceptCase
	{
		const TCHAR* Name;
		FString Body;
		ELFOperatorMove Move;
		const TCHAR* Line;
	};

	struct FRejectCase
	{
		const TCHAR* Name;
		FString Body;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVeniceWireRequestBodyTest, "LowFerry.Operator.Wire.RequestBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFVeniceWireRequestBodyTest::RunTest(const FString& Parameters)
{
	using namespace LFVeniceWireTestPrivate;

	TArray<FLFChatMessage> Messages;
	{
		FLFChatMessage System;
		System.Role = TEXT("system");
		System.Content = TEXT("You are the Operator.\nShe says \"late\" and means it.");
		Messages.Add(System);

		FLFChatMessage Hers;
		Hers.Role = TEXT("assistant");
		Hers.Content = TEXT("Low Ferry exchange. You took your time.");
		Messages.Add(Hers);

		FLFChatMessage Caller;
		Caller.Role = TEXT("user");
		Caller.Content = TEXT("The caller says: \"Who is this?\"\nAllowed moves this turn: ask, challenge");
		Messages.Add(Caller);
	}

	TArray<ELFOperatorMove> Allowed;
	Allowed.Add(ELFOperatorMove::Ask);
	Allowed.Add(ELFOperatorMove::Challenge);

	const FString Body = LFVeniceWire::BuildRequestBody(TEXT("test-model"), Messages, Allowed);

	TSharedPtr<FJsonObject> Root;
	if (!TestTrue(TEXT("the body parses back as a JSON object"), ReadObject(Body, Root)))
	{
		return false;
	}

	FString Model;
	TestTrue(TEXT("model is a string"), Root->TryGetStringField(TEXT("model"), Model));
	TestTrue(TEXT("model is the one asked for"), Model.Equals(TEXT("test-model"), ESearchCase::CaseSensitive));

	bool bStream = true;
	TestTrue(TEXT("stream is there"), Root->TryGetBoolField(TEXT("stream"), bStream));
	TestFalse(TEXT("stream is off"), bStream);

	double Temperature = 0.0;
	TestTrue(TEXT("temperature is there"), Root->TryGetNumberField(TEXT("temperature"), Temperature));
	TestTrue(TEXT("temperature is 0.7"), FMath::IsNearlyEqual(Temperature, 0.7, 1.e-6));

	int32 MaxTokens = 0;
	TestTrue(TEXT("max_tokens is there"), Root->TryGetNumberField(TEXT("max_tokens"), MaxTokens));
	TestEqual(TEXT("max_tokens"), MaxTokens, 200);

	// The messages, in the order they were given, word for word.
	const TArray<TSharedPtr<FJsonValue>>* SentMessages = nullptr;
	if (TestTrue(TEXT("messages is an array"), Root->TryGetArrayField(TEXT("messages"), SentMessages) && SentMessages != nullptr))
	{
		TestEqual(TEXT("every message is sent"), SentMessages->Num(), Messages.Num());
		for (int32 Index = 0; Index < SentMessages->Num() && Index < Messages.Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Sent = nullptr;
			FString Role;
			FString Content;
			const bool bRead = (*SentMessages)[Index].IsValid()
				&& (*SentMessages)[Index]->TryGetObject(Sent) && Sent != nullptr && Sent->IsValid()
				&& (*Sent)->TryGetStringField(TEXT("role"), Role)
				&& (*Sent)->TryGetStringField(TEXT("content"), Content);
			TestTrue(FString::Printf(TEXT("message %d has a role and content"), Index), bRead);
			TestTrue(FString::Printf(TEXT("message %d keeps its role"), Index), Role.Equals(Messages[Index].Role, ESearchCase::CaseSensitive));
			TestTrue(FString::Printf(TEXT("message %d keeps its content"), Index), Content.Equals(Messages[Index].Content, ESearchCase::CaseSensitive));
		}
	}

	// The answer's shape, with exactly the allowed move words.
	const TSharedPtr<FJsonObject> ResponseFormat = Dig(Root, { TEXT("response_format") });
	FString FormatType;
	TestTrue(TEXT("response_format is a json_schema"),
		ResponseFormat.IsValid() && ResponseFormat->TryGetStringField(TEXT("type"), FormatType) && FormatType.Equals(TEXT("json_schema"), ESearchCase::CaseSensitive));

	const TSharedPtr<FJsonObject> JsonSchema = Dig(Root, { TEXT("response_format"), TEXT("json_schema") });
	bool bStrict = false;
	TestTrue(TEXT("the schema is strict"), JsonSchema.IsValid() && JsonSchema->TryGetBoolField(TEXT("strict"), bStrict) && bStrict);

	const TSharedPtr<FJsonObject> Schema = Dig(Root, { TEXT("response_format"), TEXT("json_schema"), TEXT("schema") });
	bool bAdditional = true;
	TArray<FString> Required;
	TestTrue(TEXT("the schema allows no other properties"), Schema.IsValid() && Schema->TryGetBoolField(TEXT("additionalProperties"), bAdditional) && !bAdditional);
	TestTrue(TEXT("the schema requires move and line"),
		Schema.IsValid() && Schema->TryGetStringArrayField(TEXT("required"), Required)
		&& Required.Num() == 2 && Required.Contains(FString(TEXT("move"))) && Required.Contains(FString(TEXT("line"))));

	const TSharedPtr<FJsonObject> MoveProperty = Dig(Root, { TEXT("response_format"), TEXT("json_schema"), TEXT("schema"), TEXT("properties"), TEXT("move") });
	TArray<FString> MoveWords;
	if (TestTrue(TEXT("move has an enum of strings"), MoveProperty.IsValid() && MoveProperty->TryGetStringArrayField(TEXT("enum"), MoveWords)))
	{
		TestEqual(TEXT("the enum has one word per allowed move"), MoveWords.Num(), Allowed.Num());
		for (int32 Index = 0; Index < MoveWords.Num() && Index < Allowed.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("enum word %d is the allowed move's word"), Index),
				MoveWords[Index].Equals(LFOperator::MoveWord(Allowed[Index]), ESearchCase::CaseSensitive));
		}
	}

	const TSharedPtr<FJsonObject> LineProperty = Dig(Root, { TEXT("response_format"), TEXT("json_schema"), TEXT("schema"), TEXT("properties"), TEXT("line") });
	FString LineType;
	TestTrue(TEXT("line is a string"), LineProperty.IsValid() && LineProperty->TryGetStringField(TEXT("type"), LineType) && LineType.Equals(TEXT("string"), ESearchCase::CaseSensitive));

	// Venice's own system prompt is switched off.
	const TSharedPtr<FJsonObject> Venice = Dig(Root, { TEXT("venice_parameters") });
	bool bVenicePrompt = true;
	TestTrue(TEXT("venice_parameters.include_venice_system_prompt is there"), Venice.IsValid() && Venice->TryGetBoolField(TEXT("include_venice_system_prompt"), bVenicePrompt));
	TestFalse(TEXT("venice_parameters.include_venice_system_prompt is false"), bVenicePrompt);

	// A turn with one move allowed offers that one word and no other.
	{
		TArray<ELFOperatorMove> OnlyHangUp;
		OnlyHangUp.Add(ELFOperatorMove::HangUp);

		TSharedPtr<FJsonObject> OtherRoot;
		TArray<FString> OtherWords;
		const bool bRead = ReadObject(LFVeniceWire::BuildRequestBody(TEXT("test-model"), Messages, OnlyHangUp), OtherRoot);
		const TSharedPtr<FJsonObject> OtherMove = bRead
			? Dig(OtherRoot, { TEXT("response_format"), TEXT("json_schema"), TEXT("schema"), TEXT("properties"), TEXT("move") })
			: TSharedPtr<FJsonObject>();
		TestTrue(TEXT("one allowed move gives an enum of one word"),
			OtherMove.IsValid() && OtherMove->TryGetStringArrayField(TEXT("enum"), OtherWords)
			&& OtherWords.Num() == 1 && OtherWords[0].Equals(LFOperator::MoveWord(ELFOperatorMove::HangUp), ESearchCase::CaseSensitive));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVeniceWireReplyAcceptedTest, "LowFerry.Operator.Wire.ReplyAccepted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFVeniceWireReplyAcceptedTest::RunTest(const FString& Parameters)
{
	using namespace LFVeniceWireTestPrivate;

	const TCHAR* AskLine = TEXT("Who are you calling about?");
	const TCHAR* ChallengeLine = TEXT("You were on that deck tonight. Tell me how it went.");
	const TCHAR* OfferLine = TEXT("One cartridge in the slot, one name.");
	const TCHAR* HangUpLine = TEXT("Then there is nothing to put in the slot.");
	const TCHAR* TrickyLine = TEXT("She said \"wait\" {and} the line went quiet.");

	TArray<FAcceptCase> Cases;
	Cases.Add(FAcceptCase{ TEXT("a plain content object"),
		BodyWithContent(TurnText(TEXT("ask"), AskLine)), ELFOperatorMove::Ask, AskLine });
	Cases.Add(FAcceptCase{ TEXT("content in a code fence"),
		BodyWithContent(FString(TEXT("```json\n")) + TurnText(TEXT("challenge"), ChallengeLine) + TEXT("\n```")), ELFOperatorMove::Challenge, ChallengeLine });
	Cases.Add(FAcceptCase{ TEXT("content with prose around the object"),
		BodyWithContent(FString(TEXT("Here is her turn:\n")) + TurnText(TEXT("offer"), OfferLine) + TEXT("\nThat is all.")), ELFOperatorMove::OfferTrade, OfferLine });
	Cases.Add(FAcceptCase{ TEXT("the tool_calls form"),
		BodyWithToolCall(TurnText(TEXT("hang_up"), HangUpLine)), ELFOperatorMove::HangUp, HangUpLine });
	Cases.Add(FAcceptCase{ TEXT("a line with quotes and braces in it"),
		BodyWithContent(TurnText(TEXT("ask"), TrickyLine)), ELFOperatorMove::Ask, TrickyLine });
	Cases.Add(FAcceptCase{ TEXT("a move word in another case, with spaces"),
		BodyWithContent(TurnText(TEXT(" Challenge "), ChallengeLine)), ELFOperatorMove::Challenge, ChallengeLine });

	for (const FAcceptCase& Case : Cases)
	{
		// Start from a move that is not the expected one, so a parse that sets nothing is caught.
		ELFOperatorMove Move = Case.Move == ELFOperatorMove::Ask ? ELFOperatorMove::HangUp : ELFOperatorMove::Ask;
		FString Line;
		FString WhyNot;
		const bool bOk = LFVeniceWire::ParseReply(Case.Body, Move, Line, WhyNot);
		TestTrue(FString::Printf(TEXT("%s: accepted (%s)"), Case.Name, *WhyNot), bOk);
		TestTrue(FString::Printf(TEXT("%s: the move"), Case.Name), bOk && Move == Case.Move);
		TestTrue(FString::Printf(TEXT("%s: the line"), Case.Name), bOk && Line.Equals(Case.Line, ESearchCase::CaseSensitive));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVeniceWireReplyRejectedTest, "LowFerry.Operator.Wire.ReplyRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFVeniceWireReplyRejectedTest::RunTest(const FString& Parameters)
{
	using namespace LFVeniceWireTestPrivate;

	// A word that appears in every bad answer below, to prove a reason never quotes the body.
	const TCHAR* Marker = TEXT("Marigold");

	TArray<FRejectCase> Cases;
	Cases.Add(FRejectCase{ TEXT("an empty body"), FString() });
	Cases.Add(FRejectCase{ TEXT("a body of spaces"), FString(TEXT("  \n ")) });
	Cases.Add(FRejectCase{ TEXT("a body that is not JSON"), FString(TEXT("<html>Marigold: bad gateway</html>")) });
	Cases.Add(FRejectCase{ TEXT("no choices"), FString(TEXT("{\"error\":{\"message\":\"Marigold is overloaded\"}}")) });
	Cases.Add(FRejectCase{ TEXT("an empty list of choices"), FString(TEXT("{\"id\":\"Marigold\",\"choices\":[]}")) });
	Cases.Add(FRejectCase{ TEXT("content null with no tool calls"), BodyWithNullContent() });
	Cases.Add(FRejectCase{ TEXT("content that is prose with no object"), BodyWithContent(TEXT("Marigold is late tonight.")) });
	Cases.Add(FRejectCase{ TEXT("a move word that does not exist"), BodyWithContent(TurnText(TEXT("sing"), TEXT("Marigold."))) });
	Cases.Add(FRejectCase{ TEXT("a missing line"), BodyWithContent(TEXT("{\"move\":\"ask\",\"note\":\"Marigold\"}")) });
	Cases.Add(FRejectCase{ TEXT("a line that is a number"), BodyWithContent(TEXT("{\"move\":\"ask\",\"line\":7,\"note\":\"Marigold\"}")) });
	Cases.Add(FRejectCase{ TEXT("a missing move"), BodyWithContent(TEXT("{\"line\":\"Marigold.\"}")) });
	Cases.Add(FRejectCase{ TEXT("a move that is a number"), BodyWithContent(TEXT("{\"move\":1,\"line\":\"Marigold.\"}")) });
	Cases.Add(FRejectCase{ TEXT("a tool call whose arguments are not an object"), BodyWithToolCall(TEXT("Marigold")) });

	for (const FRejectCase& Case : Cases)
	{
		ELFOperatorMove Move = ELFOperatorMove::Ask;
		FString Line;
		FString WhyNot;
		const bool bOk = LFVeniceWire::ParseReply(Case.Body, Move, Line, WhyNot);
		TestFalse(FString::Printf(TEXT("%s: rejected"), Case.Name), bOk);
		TestFalse(FString::Printf(TEXT("%s: says why"), Case.Name), WhyNot.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s: the reason is short"), Case.Name), WhyNot.Len() <= 80);
		TestFalse(FString::Printf(TEXT("%s: the reason does not quote the body"), Case.Name), WhyNot.Contains(Marker));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVeniceWireSafeBaseUrlTest, "LowFerry.Operator.Wire.SafeBaseUrl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFVeniceWireSafeBaseUrlTest::RunTest(const FString& Parameters)
{
	// Where the key may go: anywhere encrypted, or this machine.
	const TCHAR* Safe[] =
	{
		TEXT("https://api.venice.ai/api/v1"),
		TEXT("HTTPS://api.venice.ai/api/v1"),
		TEXT("http://127.0.0.1:8765/good/v1"),
		TEXT("http://127.0.0.1"),
		TEXT("http://localhost:8765/fault/3/v1"),
		TEXT("http://localhost/v1"),
		TEXT("http://[::1]:8765/good/v1"),
	};
	for (const TCHAR* Url : Safe)
	{
		TestTrue(FString::Printf(TEXT("the key may be sent to %s"), Url), LFVeniceWire::IsSafeBaseUrl(Url));
	}

	// Where it may not: plain http to any other machine, however the address is dressed.
	const TCHAR* Unsafe[] =
	{
		TEXT(""),
		TEXT("https://"),
		TEXT("http://api.venice.ai/api/v1"),
		TEXT("http://example.com/v1"),
		TEXT("http://127.0.0.1.example.com/v1"),
		TEXT("http://localhost.example.com/v1"),
		TEXT("http://localhost:80@example.com/v1"),
		TEXT("http://127.0.0.10/v1"),
		TEXT("ftp://127.0.0.1/v1"),
		TEXT("api.venice.ai/api/v1"),
	};
	for (const TCHAR* Url : Unsafe)
	{
		TestFalse(FString::Printf(TEXT("the key may not be sent to '%s'"), Url), LFVeniceWire::IsSafeBaseUrl(Url));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVeniceWireErrorMessageTest, "LowFerry.Operator.Wire.ErrorMessage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFVeniceWireErrorMessageTest::RunTest(const FString& Parameters)
{
	using namespace LFVeniceWireTestPrivate;

	// The shapes a refusal comes in.
	TestEqual(TEXT("error as a string"), LFVeniceWire::ErrorMessage(TEXT("{\"error\":\"Authentication failed\"}")), FString(TEXT("Authentication failed")));
	TestEqual(TEXT("error as an object with a message"), LFVeniceWire::ErrorMessage(TEXT("{\"error\":{\"message\":\"Invalid model\",\"code\":\"bad_request\"}}")), FString(TEXT("Invalid model")));
	TestEqual(TEXT("a top-level message"), LFVeniceWire::ErrorMessage(TEXT("{\"message\":\"Too many requests\"}")), FString(TEXT("Too many requests")));

	// Nothing to say: no message is made up, and a body that is not JSON is never quoted.
	TestTrue(TEXT("an empty body"), LFVeniceWire::ErrorMessage(FString()).IsEmpty());
	TestTrue(TEXT("a body that is not JSON"), LFVeniceWire::ErrorMessage(TEXT("<html>bad gateway</html>")).IsEmpty());
	TestTrue(TEXT("an object with no error"), LFVeniceWire::ErrorMessage(TEXT("{\"id\":\"x\",\"choices\":[]}")).IsEmpty());
	TestTrue(TEXT("an error that is a number"), LFVeniceWire::ErrorMessage(TEXT("{\"error\":500}")).IsEmpty());
	TestTrue(TEXT("a good answer"), LFVeniceWire::ErrorMessage(BodyWithContent(TurnText(TEXT("ask"), TEXT("Who are you calling about?")))).IsEmpty());

	// Fit for one log line.
	TestEqual(TEXT("line breaks become spaces"), LFVeniceWire::ErrorMessage(TEXT("{\"error\":\"first\\nsecond\\r\\n\"}")), FString(TEXT("first second")));

	const TSharedPtr<FJsonObject> Long = MakeShared<FJsonObject>();
	Long->SetStringField(TEXT("error"), FString::ChrN(500, TEXT('x')));
	TestEqual(TEXT("a long message is cut to 200 characters"), LFVeniceWire::ErrorMessage(WriteObject(Long)).Len(), 200);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
