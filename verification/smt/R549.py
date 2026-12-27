"""The ownership epoch advances if and only if the transfer commits. A service transfer also requires a resident target and a current scope."""

from z3 import And, Bool, If, Int

epoch = Int("epoch")
commit = Bool("commit")
domain = And(epoch > 0, epoch < 2**64 - 1)
next_epoch = If(commit, epoch + 1, epoch)
claim = (next_epoch > epoch) == commit
witness = And(commit, epoch == 1)
mutant = (epoch + 1 > epoch) == commit

resident = Bool("resident")
current = Bool("current")
service_epoch = If(And(resident, current), next_epoch, epoch)
eligible = And(commit, current, resident)
claim = And(claim, (service_epoch > epoch) == eligible)
witness = And(witness, resident, current)
mutant = If(
    Bool("skip_residence"), (If(current, next_epoch, epoch) > epoch) == eligible, mutant
)
