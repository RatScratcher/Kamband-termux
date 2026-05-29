#!/bin/bash
# ~/kam3000/Kamband-termux/qwen-diff.sh v6 (Debug Mode)
KEY="f7Npv7lIMi8XxejlWK6PKwKy1Cnf9SxG"
MODEL="Qwen/Qwen3.5-9B"
PROMPT_FILE="${1:-prompt.txt}"

if [ ! -f "$PROMPT_FILE" ]; then echo "❌ File not found: $PROMPT_FILE" >&2; exit 1; fi

# Check size (legacy C files often exceed context limits)
SIZE=$(wc -c < "$PROMPT_FILE")
echo "📏 Prompt size: $SIZE bytes (~$(( SIZE / 4 )) tokens est.)" >&2
if [ "$SIZE" -gt 120000 ]; then
  echo "⚠️  Too large for single request. Split or focus on specific functions." >&2
fi

# Encode safely
PROMPT_JSON=$(jq -R -s '.' "$PROMPT_FILE" 2>/dev/null)
if [ $? -ne 0 ]; then echo "❌ jq encoding failed" >&2; exit 1; fi

PAYLOAD=$(jq -n --arg model "$MODEL" --argjson prompt "$PROMPT_JSON" \
  '{model: $model, messages: [{role: "user", content: $prompt}], max_tokens: 32768, temperature: 0.1}')

# Request & capture HTTP code
HTTP=$(curl -s -o response.json -w "%{http_code}" \
  -X POST https://api.deepinfra.com/v1/openai/chat/completions \
  -H "Authorization: Bearer $KEY" -H "Content-Type: application/json" -d "$PAYLOAD")

if [ "$HTTP" != "200" ]; then
  echo "❌ HTTP $HTTP. Raw API response:" >&2
  cat response.json >&2
  exit 1
fi

ERR=$(jq -r '.error.message // empty' response.json)
if [ -n "$ERR" ]; then
  echo "❌ API Error: $ERR" >&2
  cat response.json >&2
  exit 1
fi

CONTENT=$(jq -r '.choices[0].message.content // empty' response.json)
if [ -z "$CONTENT" ]; then echo "❌ Empty response. Check response.json" >&2; exit 1; fi

TOTAL=$(jq -r '.usage.total_tokens // 0' response.json)
COST=$(jq -r '.usage.estimated_cost // 0' response.json)
echo "📊 Tokens: $TOTAL | 💰 Est. cost: \$$COST"
echo "$CONTENT"
rm -f response.json
