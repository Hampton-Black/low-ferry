#include "Operator/LFVeniceWire.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace LFVeniceWirePrivate
{
	/** The longest piece of the service's own error text that is kept for the log. */
	constexpr int32 ErrorMessageMaxChars = 200;

	/** A JSON array of strings. */
	TArray<TSharedPtr<FJsonValue>> StringArray(const TArray<FString>& Strings)
	{
		TArray<TSharedPtr<FJsonValue>> Values;
		Values.Reserve(Strings.Num());
		for (const FString& String : Strings)
		{
			Values.Add(MakeShared<FJsonValueString>(String));
		}
		return Values;
	}

	/** { "type": "string" }, the schema of a plain string property. */
	TSharedPtr<FJsonObject> StringProperty()
	{
		const TSharedPtr<FJsonObject> Property = MakeShared<FJsonObject>();
		Property->SetStringField(TEXT("type"), FString(TEXT("string")));
		return Property;
	}

	/**
	 * Parses Text as exactly one JSON object. False for anything else: an array, a bare
	 * value, or an object with other text before or after it.
	 */
	bool ParseObject(const FString& Text, TSharedPtr<FJsonObject>& OutObject)
	{
		OutObject.Reset();
		if (Text.TrimStartAndEnd().IsEmpty())
		{
			return false;
		}

		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, OutObject) && OutObject.IsValid();
	}

	/** Reads her move and her line out of the object the model wrote. The reason never quotes the model. */
	bool ReadTurn(const FJsonObject& Object, ELFOperatorMove& OutMove, FString& OutLine, FString& OutWhyNot)
	{
		const TSharedPtr<FJsonValue> MoveValue = Object.TryGetField(TEXT("move"));
		if (!MoveValue.IsValid() || MoveValue->IsNull())
		{
			OutWhyNot = TEXT("the answer has no move");
			return false;
		}
		// A number or a flag would convert to text; only a real string is a move word.
		FString MoveText;
		if (MoveValue->Type != EJson::String || !MoveValue->TryGetString(MoveText))
		{
			OutWhyNot = TEXT("the move is not a string");
			return false;
		}
		ELFOperatorMove Move = ELFOperatorMove::Ask;
		if (!LFOperator::ParseMoveWord(MoveText, Move))
		{
			OutWhyNot = TEXT("the move is not a known move word");
			return false;
		}

		const TSharedPtr<FJsonValue> LineValue = Object.TryGetField(TEXT("line"));
		if (!LineValue.IsValid() || LineValue->IsNull())
		{
			OutWhyNot = TEXT("the answer has no line");
			return false;
		}
		FString LineText;
		if (LineValue->Type != EJson::String || !LineValue->TryGetString(LineText))
		{
			OutWhyNot = TEXT("the line is not a string");
			return false;
		}

		OutMove = Move;
		OutLine = MoveTemp(LineText);
		return true;
	}

	/**
	 * Tries Text as the answer: whole first, then cut down to its first '{' through its
	 * last '}', which is what is left of an object wrapped in prose or a code fence.
	 */
	bool ReadTurnFromText(const FString& Text, ELFOperatorMove& OutMove, FString& OutLine, FString& OutWhyNot)
	{
		TSharedPtr<FJsonObject> Object;
		if (ParseObject(Text, Object))
		{
			return ReadTurn(*Object, OutMove, OutLine, OutWhyNot);
		}

		int32 First = INDEX_NONE;
		int32 Last = INDEX_NONE;
		if (Text.FindChar(TEXT('{'), First) && Text.FindLastChar(TEXT('}'), Last) && Last > First)
		{
			if (ParseObject(Text.Mid(First, Last - First + 1), Object))
			{
				return ReadTurn(*Object, OutMove, OutLine, OutWhyNot);
			}
		}

		OutWhyNot = TEXT("the answer is not a JSON object");
		return false;
	}
}

FString LFVeniceWire::BuildRequestBody(const FString& Model, const TArray<FLFChatMessage>& Messages, const TArray<ELFOperatorMove>& Allowed)
{
	const TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("model"), Model);
	Root->SetBoolField(TEXT("stream"), false);
	Root->SetNumberField(TEXT("temperature"), 0.7);
	Root->SetNumberField(TEXT("max_tokens"), 200.0);

	TArray<TSharedPtr<FJsonValue>> MessageValues;
	MessageValues.Reserve(Messages.Num());
	for (const FLFChatMessage& Message : Messages)
	{
		const TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("role"), Message.Role);
		Entry->SetStringField(TEXT("content"), Message.Content);
		MessageValues.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("messages"), MessageValues);

	// The answer's shape: one move out of the allowed ones, and one line.
	TArray<FString> MoveWords;
	for (const ELFOperatorMove Move : Allowed)
	{
		MoveWords.AddUnique(FString(LFOperator::MoveWord(Move)));
	}

	const TSharedPtr<FJsonObject> MoveProperty = LFVeniceWirePrivate::StringProperty();
	MoveProperty->SetArrayField(TEXT("enum"), LFVeniceWirePrivate::StringArray(MoveWords));

	const TSharedPtr<FJsonObject> Properties = MakeShared<FJsonObject>();
	Properties->SetObjectField(TEXT("move"), MoveProperty);
	Properties->SetObjectField(TEXT("line"), LFVeniceWirePrivate::StringProperty());

	const TSharedPtr<FJsonObject> Schema = MakeShared<FJsonObject>();
	Schema->SetStringField(TEXT("type"), FString(TEXT("object")));
	Schema->SetBoolField(TEXT("additionalProperties"), false);
	Schema->SetArrayField(TEXT("required"), LFVeniceWirePrivate::StringArray({ FString(TEXT("move")), FString(TEXT("line")) }));
	Schema->SetObjectField(TEXT("properties"), Properties);

	const TSharedPtr<FJsonObject> JsonSchema = MakeShared<FJsonObject>();
	JsonSchema->SetStringField(TEXT("name"), FString(TEXT("operator_turn")));
	JsonSchema->SetBoolField(TEXT("strict"), true);
	JsonSchema->SetObjectField(TEXT("schema"), Schema);

	const TSharedPtr<FJsonObject> ResponseFormat = MakeShared<FJsonObject>();
	ResponseFormat->SetStringField(TEXT("type"), FString(TEXT("json_schema")));
	ResponseFormat->SetObjectField(TEXT("json_schema"), JsonSchema);
	Root->SetObjectField(TEXT("response_format"), ResponseFormat);

	// Venice's own additions: no house system prompt, and no thinking out loud in the answer.
	const TSharedPtr<FJsonObject> Venice = MakeShared<FJsonObject>();
	Venice->SetBoolField(TEXT("include_venice_system_prompt"), false);
	Venice->SetBoolField(TEXT("strip_thinking_response"), true);
	Venice->SetBoolField(TEXT("disable_thinking"), true);
	Root->SetObjectField(TEXT("venice_parameters"), Venice);

	FString Body;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Body);
	FJsonSerializer::Serialize(Root, Writer);
	return Body;
}

bool LFVeniceWire::ParseReply(const FString& ResponseBody, ELFOperatorMove& OutMove, FString& OutLine, FString& OutWhyNot)
{
	OutLine.Reset();
	OutWhyNot.Reset();

	if (ResponseBody.TrimStartAndEnd().IsEmpty())
	{
		OutWhyNot = TEXT("the body is empty");
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	if (!LFVeniceWirePrivate::ParseObject(ResponseBody, Root))
	{
		OutWhyNot = TEXT("the body is not a JSON object");
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* Choices = nullptr;
	if (!Root->TryGetArrayField(TEXT("choices"), Choices) || Choices == nullptr || Choices->Num() == 0)
	{
		OutWhyNot = TEXT("the body has no choices");
		return false;
	}

	const TSharedPtr<FJsonValue>& FirstChoice = (*Choices)[0];
	const TSharedPtr<FJsonObject>* Choice = nullptr;
	if (!FirstChoice.IsValid() || !FirstChoice->TryGetObject(Choice) || Choice == nullptr || !Choice->IsValid())
	{
		OutWhyNot = TEXT("the first choice is not an object");
		return false;
	}

	const TSharedPtr<FJsonObject>* Message = nullptr;
	if (!(*Choice)->TryGetObjectField(TEXT("message"), Message) || Message == nullptr || !Message->IsValid())
	{
		OutWhyNot = TEXT("the first choice has no message");
		return false;
	}

	// The reason kept is the first one found: content is where the answer is meant to be.
	FString WhyNot;

	// 1 and 2: the content, which may be missing, null, or a string.
	const TSharedPtr<FJsonValue> Content = (*Message)->TryGetField(TEXT("content"));
	FString ContentText;
	const bool bHasContent = Content.IsValid() && Content->Type == EJson::String
		&& Content->TryGetString(ContentText) && !ContentText.TrimStartAndEnd().IsEmpty();
	if (bHasContent)
	{
		if (LFVeniceWirePrivate::ReadTurnFromText(ContentText, OutMove, OutLine, WhyNot))
		{
			return true;
		}
	}

	// 3: the same object, sent as the arguments of a tool call.
	const TArray<TSharedPtr<FJsonValue>>* ToolCalls = nullptr;
	const bool bHasToolCalls = (*Message)->TryGetArrayField(TEXT("tool_calls"), ToolCalls) && ToolCalls != nullptr && ToolCalls->Num() > 0;
	if (bHasToolCalls)
	{
		FString ToolWhyNot = TEXT("the tool call has no arguments");

		const TSharedPtr<FJsonValue>& FirstCall = (*ToolCalls)[0];
		const TSharedPtr<FJsonObject>* Call = nullptr;
		const TSharedPtr<FJsonObject>* Function = nullptr;
		if (FirstCall.IsValid() && FirstCall->TryGetObject(Call) && Call != nullptr && Call->IsValid()
			&& (*Call)->TryGetObjectField(TEXT("function"), Function) && Function != nullptr && Function->IsValid())
		{
			const TSharedPtr<FJsonValue> Arguments = (*Function)->TryGetField(TEXT("arguments"));
			FString ArgumentsText;
			const TSharedPtr<FJsonObject>* ArgumentsObject = nullptr;
			if (Arguments.IsValid() && Arguments->Type == EJson::String && Arguments->TryGetString(ArgumentsText))
			{
				// The usual form: the arguments are JSON inside a string.
				if (LFVeniceWirePrivate::ReadTurnFromText(ArgumentsText, OutMove, OutLine, ToolWhyNot))
				{
					return true;
				}
			}
			else if (Arguments.IsValid() && Arguments->TryGetObject(ArgumentsObject) && ArgumentsObject != nullptr && ArgumentsObject->IsValid())
			{
				// Some servers send the arguments already as an object.
				if (LFVeniceWirePrivate::ReadTurn(**ArgumentsObject, OutMove, OutLine, ToolWhyNot))
				{
					return true;
				}
			}
		}

		if (WhyNot.IsEmpty())
		{
			WhyNot = ToolWhyNot;
		}
	}

	if (WhyNot.IsEmpty())
	{
		WhyNot = TEXT("the message has no content and no tool call");
	}

	OutLine.Reset();
	OutWhyNot = WhyNot;
	return false;
}

bool LFVeniceWire::IsSafeBaseUrl(const FString& BaseUrl)
{
	const FString Url = BaseUrl.TrimStartAndEnd();

	const TCHAR* const Secure = TEXT("https://");
	if (Url.StartsWith(Secure, ESearchCase::IgnoreCase))
	{
		return Url.Len() > FCString::Strlen(Secure);
	}

	// Plain http only to this machine. A user name in the address ("http://localhost@elsewhere")
	// would point it somewhere else, so an address holding one is refused.
	if (Url.Contains(TEXT("@")))
	{
		return false;
	}
	const TCHAR* const ThisMachine[] = { TEXT("http://127.0.0.1"), TEXT("http://localhost"), TEXT("http://[::1]") };
	for (const TCHAR* Prefix : ThisMachine)
	{
		if (!Url.StartsWith(Prefix, ESearchCase::IgnoreCase))
		{
			continue;
		}
		// The host must end there: a port, a path, or nothing.
		const int32 After = FCString::Strlen(Prefix);
		if (Url.Len() == After || Url[After] == TEXT(':') || Url[After] == TEXT('/'))
		{
			return true;
		}
	}
	return false;
}

FString LFVeniceWire::ErrorMessage(const FString& ResponseBody)
{
	TSharedPtr<FJsonObject> Root;
	if (!LFVeniceWirePrivate::ParseObject(ResponseBody, Root))
	{
		return FString();
	}

	FString Message;
	const TSharedPtr<FJsonValue> Error = Root->TryGetField(TEXT("error"));
	const TSharedPtr<FJsonObject>* ErrorObject = nullptr;
	if (Error.IsValid() && Error->Type == EJson::String)
	{
		Error->TryGetString(Message);
	}
	else if (Error.IsValid() && Error->Type == EJson::Object && Error->TryGetObject(ErrorObject) && ErrorObject != nullptr && ErrorObject->IsValid())
	{
		const TSharedPtr<FJsonValue> Inner = (*ErrorObject)->TryGetField(TEXT("message"));
		if (Inner.IsValid() && Inner->Type == EJson::String)
		{
			Inner->TryGetString(Message);
		}
	}
	if (Message.IsEmpty())
	{
		const TSharedPtr<FJsonValue> Top = Root->TryGetField(TEXT("message"));
		if (Top.IsValid() && Top->Type == EJson::String)
		{
			Top->TryGetString(Message);
		}
	}

	// One line for the log, and not a long one.
	Message.ReplaceCharInline(TEXT('\r'), TEXT(' '), ESearchCase::CaseSensitive);
	Message.ReplaceCharInline(TEXT('\n'), TEXT(' '), ESearchCase::CaseSensitive);
	Message.ReplaceCharInline(TEXT('\t'), TEXT(' '), ESearchCase::CaseSensitive);
	Message.TrimStartAndEndInline();
	if (Message.Len() > LFVeniceWirePrivate::ErrorMessageMaxChars)
	{
		Message.LeftInline(LFVeniceWirePrivate::ErrorMessageMaxChars);
	}
	return Message;
}
