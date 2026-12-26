---------------------------- MODULE Candidate ---------------------------
EXTENDS Naturals
VARIABLES state, pending, valid
vars == <<state, pending, valid>>
Init == /\ state = 0 /\ pending = FALSE /\ valid = FALSE
Propose == /\ ~pending /\ pending' = TRUE /\ valid' \in BOOLEAN
           /\ UNCHANGED state
Resolve == /\ pending /\ pending' = FALSE /\ UNCHANGED valid
           /\ state' = IF valid THEN 1 - state ELSE state
Next == Propose \/ Resolve
Bounded == state \in 0..1 /\ pending \in BOOLEAN /\ valid \in BOOLEAN
Safe == [][(~(pending /\ valid) => state' = state)]_vars
Progress == WF_vars(Resolve) => [](pending => <>(~pending))
=========================================================================
