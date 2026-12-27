# GCC allocation-fixture correction

The first published `7ae1389` CI run failed on Ubuntu/Python 3.9 because GCC
treated the test allocation hook's one-line `if`/`throw` formatting as
`-Werror=misleading-indentation`. The other two matrix jobs were canceled by
fail-fast. Their exact job metadata and the failed log are retained here.

The correction adds explicit braces around the successful allocation return.
It changes no runtime header, Python build API, compiler flag or numerical
threshold. Both affected native test methods passed afterward, covering the
default/off contract recipes and example. Hosted successor CI remains a
separate gate; the earlier failed run is not replaced by that follow-up.

The previous SDK34 build against `7ae1389` remains a separate successful build
record. It is not relabeled as using the successor pin. A fresh environment and
build context will bind the final successor before further qualification.
