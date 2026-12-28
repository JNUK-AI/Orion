// OR-05. Host enumerates integer grid lines and orders distinct cuts.
record Point { x: f64, y: f64 }
fn cut(a: f64, b: f64, grid: f64) -> Option<f64> {
  if (a < grid && grid < b) || (b < grid && grid < a) {
    return Option<f64>::Some((grid - a) / (b - a));
  }
  return Option<f64>::None;
}
fn interpolate(p: Point, q: Point, t: f64) -> Point {
  return Point { x: p.x + t * (q.x - p.x), y: p.y + t * (q.y - p.y) };
}
