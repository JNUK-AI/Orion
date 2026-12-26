"""The ownership epoch advances if and only if the transfer commits."""

from z3 import And, Bool, If, Int

epoch = Int("epoch")
commit = Bool("commit")
domain = And(epoch > 0, epoch < 2**64 - 1)
next_epoch = If(commit, epoch + 1, epoch)
claim = (next_epoch > epoch) == commit
witness = And(commit, epoch == 1)
mutant = (epoch + 1 > epoch) == commit
