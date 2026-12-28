#pragma once

#include "CoreMinimal.h"
#include "Rules/LFOperatorRules.h"
#include "Rules/LFTypes.h"

/**
 * The exact bytes exchanged with Venice AI's OpenAI-compatible chat endpoint.
 * Plain functions with no network in them, so they are unit-tested headless.
 */
namespace LFVeniceWire
{
	/**
	 * The JSON body for POST {base}/chat/completions:
	 * {
	 *   "model": Model,
	 *   "stream": false,
	 *   "temperature": 0.7,
	 *   "max_tokens": 200,
	 *   "messages": [ {"role": ..., "content": ...}, ... ],
	 *   "response_format": { "type": "json_schema", "json_schema": { "name": "operator_turn", "strict": true,
	 *       "schema": { "type": "object", "additionalProperties": false, "required": ["move", "line"],
	 *           "properties": { "move": { "type": "string", "enum": [the allowed move words] },
	 *                           "line": { "type": "string" } } } } },
	 *   "venice_parameters": { "include_venice_system_prompt": false, "strip_thinking_response": true, "disable_thinking": true }
	 * }
	 * Move words come from LFOperator::MoveWord.
	 */
	FString BuildRequestBody(const FString& Model, const TArray<FLFChatMessage>& Messages, const TArray<ELFOperatorMove>& Allowed);

	/**
	 * Reads her move and line out of a response body. Tries, in order:
	 * 1. choices[0].message.content parsed as a JSON object with "move" and "line";
	 * 2. the same after cutting content down to its first '{' through its last '}' (models
	 *    sometimes wrap the object in prose or a code fence);
	 * 3. choices[0].message.tool_calls[0].function.arguments parsed the same way.
	 * Returns false with a short reason (never the body itself) if none works, if "move" is
	 * not a known move word, or if "line" is missing or not a string.
	 */
	bool ParseReply(const FString& ResponseBody, ELFOperatorMove& OutMove, FString& OutLine, FString& OutWhyNot);
}
