from __future__ import annotations
import argparse
import json
import sys
from .correction import Corrector
from .session import TypingSession
from .personal import PersonalStore


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description="Viet Keyboard by TD — local MVP")
    sub = parser.add_subparsers(dest="command", required=True)
    compose = sub.add_parser("compose", help="Convert raw Telex/VNI keystrokes")
    compose.add_argument("text")
    compose.add_argument("--method", choices=("telex", "vni", "english"), default="telex")
    compose.add_argument("--no-correct", action="store_true")
    compose.add_argument("--protect", action="append", default=[])
    correct = sub.add_parser("correct", help="Correct an already composed Unicode token")
    correct.add_argument("text")
    correct.add_argument("--protect", action="append", default=[])
    correct.add_argument("--context", default="", help="Previous words, supplied explicitly")
    correct_text = sub.add_parser("correct-text", help="Correct supplied Unicode text using local left context")
    correct_text.add_argument("text")
    correct_text.add_argument("--protect", action="append", default=[])
    correct_text.add_argument("--no-correct", action="store_true")
    sub.add_parser("demo", help="Open the local typing playground")
    personal = sub.add_parser("personal", help="Manage persistent local choices")
    personal_sub = personal.add_subparsers(dest="action", required=True)
    learn = personal_sub.add_parser("learn")
    learn.add_argument("source"); learn.add_argument("target")
    for action in ("protect", "forget"):
        personal_sub.add_parser(action).add_argument("source")
    personal_sub.add_parser("list")
    learning = personal_sub.add_parser("learning")
    learning.add_argument("value", choices=("on", "off"))
    args = parser.parse_args()
    if args.command == "personal":
        corrector = Corrector(personal_store=PersonalStore())
        if args.action == "list":
            data = corrector.personal_store.load()
            print(json.dumps({"learning": data.learning, "protected": sorted(data.protected),
                              "replacements": data.replacements}, ensure_ascii=False))
        else:
            kind = "replace" if args.action == "learn" else args.action
            corrector.update_personal(kind, getattr(args, "source", ""), getattr(args, "target", ""),
                                      learning=getattr(args, "value", "on") == "on")
            print("Đã lưu từ điển cá nhân local.")
        return
    if args.command == "demo":
        from .demo import main as demo_main
        demo_main()
    elif args.command == "compose":
        session = TypingSession(args.method, Corrector(protected_words=args.protect, personal_store=PersonalStore()), not args.no_correct)
        try:
            print(session.type_text(args.text))
        finally:
            session.close()
    elif args.command == "correct-text":
        print(Corrector(protected_words=args.protect, personal_store=PersonalStore()).correct_text(args.text, enabled=not args.no_correct))
    else:
        result = Corrector(protected_words=args.protect, personal_store=PersonalStore()).correct(args.text, left_context=tuple(args.context.split()))
        print(json.dumps({"original": result.original, "replacement": result.replacement,
                          "reason": result.reason, "suggestions": result.suggestions}, ensure_ascii=False))


if __name__ == "__main__":
    main()
