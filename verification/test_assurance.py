"""Check the independent bounded control and evidence lifetime."""

import unittest
from assurance import link, publishable, current_history, history, review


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

    def test_measurement(self):
        """Do not transfer real arithmetic to a different implementation bound."""
        proof = history() | {
            "kind": "mathematical",
            "arithmetic": "real",
            "result": "proved",
            "floating_claim": True,
        }
        graph = {"proof": proof}
        current = current_history()
        self.assertEqual(review(graph, current)["proof"]["verdict"], "unknown")
        for bounds, expected in (("other", "unknown"), (proof["bounds"], "proved")):
            sample = history() | {
                "kind": "numerical",
                "arithmetic": "floating",
                "result": "tested",
                "bounds": bounds,
                "guarantee": "The measured error is within the bound.",
            }
            graph["sample"] = sample
            graph["proof"] = proof | {"assumptions": [link("sample", sample)]}
            self.assertEqual(review(graph, current)["proof"]["verdict"], expected)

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
