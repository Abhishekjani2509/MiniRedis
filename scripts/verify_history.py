"""Verify the reviewed history schedule without mutating Git."""
import datetime,json,subprocess
from pathlib import Path
schedule=json.loads(Path(__file__).with_name("history_schedule.json").read_text())
log=subprocess.check_output(["git","log","--reverse","--format=%aI%x09%cI%x09%ae%x09%s"],text=True).splitlines()
assert len(log)==len(schedule),(len(log),len(schedule))
for actual,expected in zip(log,schedule):
    author,committer,email,message=actual.split("\t",3)
    assert author==committer==expected["date"],(author,committer,expected)
    assert message==expected["message"],(message,expected)
    assert email=="64023525+Abhishekjani2509@users.noreply.github.com",email
    day=datetime.datetime.fromisoformat(author).date()
    assert datetime.date(2026,5,4)<=day<=datetime.date(2026,7,20)
print(f"Verified {len(schedule)} commit dates, messages and author identities.")
