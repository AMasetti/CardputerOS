import json, sys

def load():
    try:
        return json.load(sys.stdin)
    except Exception:
        return {}

def deny(reason):
    print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse",
        "permissionDecision": "deny", "permissionDecisionReason": reason}}))

def context(event, text):
    print(json.dumps({"hookSpecificOutput": {"hookEventName": event, "additionalContext": text}}))

def tail(text, n=25):
    lines = text.strip().splitlines()
    return "\n".join(lines[-n:])
