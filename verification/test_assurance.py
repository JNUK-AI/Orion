"""Check the independent bounded control and evidence lifetime."""

import unittest
from assurance import fingerprint, link, publishable, current_history, history, review


class Assurance(unittest.TestCase):
    """Check original evidence and failed replay."""

    def test_history(self):
        """A timeout cannot refresh the old result."""
        record = history()
        self.assertEqual(
            review({"cap": record}, current_history())["cap"]["verdict"], "bounded"
        )
        record["result"] = "timeout"
        self.assertEqual(
            review({"cap": record}, current_history())["cap"]["verdict"], "unknown"
        )

    def test_dependencies(self):
        """Hold missing, unresolved, changed and circular premises."""
        cap = history()
        demand = cap | {"assumptions": [link("cap", cap)]}
        graph = {"use": demand}
        current = current_history()
        self.assertFalse(publishable(review(graph, current), ["use"]))
        graph["cap"] = cap
        self.assertTrue(publishable(review(graph, current), ["use"]))
        self.assertFalse(publishable(review(graph, current), ["missing"]))
        graph["cap"] = cap | {"assumptions": [{"requires": "a prerequisite"}]}
        self.assertEqual(review(graph, current)["cap"]["verdict"], "unknown")
        graph["cap"] = cap | {"assumptions": [link("use", demand)]}
        self.assertFalse(publishable(review(graph, current), ["use"]))
        graph["cap"] = cap | {"guarantee": "a different guarantee"}
        self.assertIn(
            ("contradicted", ["use", "cap", "guarantee"]),
            review(graph, current)["use"]["issues"],
        )

    def example(self):
        """Keep the observable, method and current result independent of the link."""
        target = dict(
            observable="energy",
            unit="J",
            domain="0..1 s",
            norm="maximum absolute",
            tolerance=1,
            method="reference sweep",
        )
        proof = history() | dict(
            kind="mathematical",
            arithmetic="real",
            result="proved",
            floating_claim=True,
            measurement=target,
            guarantee="Energy error below one joule",
        )
        current = current_history()
        self.assertEqual(
            review({"proof": proof}, current)["proof"]["verdict"], "unknown"
        )
        sample = history() | dict(
            kind="numerical",
            arithmetic="floating",
            result="tested",
            method=target["method"],
            measurement=target,
            guarantee=proof["guarantee"],
            evidence="sample.json#energy",
        )
        sample["pins"]["sample.json"] = current["sample.json"] = fingerprint([0.25])
        return proof, sample, current

    def test_measurement(self):
        """Only a separately pinned result can support the same target."""
        proof, sample, current = self.example()
        target = proof["measurement"]
        self.check_sample(proof, sample, current, "unknown")
        current["measurement:sample.json#energy"] = fingerprint(sample)
        self.check_sample(proof, sample, current, "proved")
        self.check_sample(proof, sample | dict(bounds="other"), current, "unknown")
        for key, value in dict(
            unit="K",
            observable="temperature",
            domain="0..0.1 s",
            norm="mean",
            tolerance=2,
            method="other",
        ).items():
            changed = sample | dict(measurement=target | {key: value})
            inventory = current | {
                "measurement:sample.json#energy": fingerprint(changed)
            }
            self.check_sample(proof, changed, inventory, "unknown")
        wrong = sample | dict(guarantee="Temperature error below one kelvin")
        self.check_sample(proof, wrong, current, "unknown")
        indexed = current | {"measurement:sample.json#energy": fingerprint(wrong)}
        self.check_sample(proof, wrong, indexed, "unknown")
        self.check_sample(
            proof,
            sample,
            current | {"measurement:sample.json#energy": fingerprint(wrong)},
            "unknown",
        )
        self.check_sample(proof, sample, current | {"sample.json": "expired"}, "stale")

    def check_sample(self, proof, sample, current, expected):
        """Refresh the link to expose mistakes that ordinary expiry cannot detect."""
        target = proof | {"assumptions": [link("sample", sample)]}
        result = review({"proof": target, "sample": sample}, current)
        self.assertEqual(result["proof"]["verdict"], expected)

    def test_untyped(self):
        """Reject a temperature report offered as an energy bound."""
        proof = history() | dict(
            kind="mathematical",
            arithmetic="real",
            floating_claim=True,
            result="proved",
            guarantee="Energy error",
        )
        sample = history() | dict(
            kind="numerical",
            arithmetic="floating",
            result="tested",
            guarantee="Temperature error",
        )
        self.check_sample(proof, sample, current_history(), "unknown")

    def test_failures(self):
        """Keep original results separate from later assessments."""
        cap = history()
        current = current_history()
        graph = {"cap": cap | {"result": "failed"}}
        self.assertEqual(review(graph, current)["cap"]["verdict"], "contradicted")
        del current[cap["implementation"]]
        self.assertEqual(review({"cap": cap}, current)["cap"]["verdict"], "stale")
        self.assertEqual(cap["result"], "bounded")


if __name__ == "__main__":
    unittest.main()
