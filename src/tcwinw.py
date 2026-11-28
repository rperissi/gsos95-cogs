# CoGS fork: tcwin.py as with --wide, so the test folder's loop runs both.
# The card's engine is one that takes a width (c=10 and w=, cogs-web/gs/rows.h):
# the window keeps its size and the page follows its width. The answers are
# the ones kept in tcwinw.fix; --live and CWWEBD are tcwin.py's.
import sys
sys.argv.insert(1, '--wide')
exec(compile(open('tcwin.py').read(), 'tcwin.py', 'exec'))
