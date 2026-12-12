require 'test_helper'

# GSL::MovStat is compiled only when the linked GSL is 2.5 or newer.
class MovStatTest < GSL::TestCase
  def self.available?
    return false unless defined?(GSL::MovStat)

    major, minor, = GSL::GSL_VERSION.split('.').map(&:to_i)
    major > 2 || (major == 2 && minor >= 5)
  end

  def setup
    omit 'GSL::MovStat requires GSL 2.5 or later' unless self.class.available?
  end

  SAMPLES = [1.0, 4.0, 2.5, 8.0, 3.0, 7.5, 5.0, 6.0].freeze
  MAD_SCALE = 1.482602218505602
  SN_SCALE = 1.1926
  QN_SCALE = 2.21914
  SN_CN = {
    2 => 0.743, 3 => 1.851, 4 => 0.954, 5 => 1.351,
    6 => 0.993, 7 => 1.198, 8 => 1.005, 9 => 1.131
  }.freeze
  QN_DN = {
    2 => 0.399356, 3 => 0.99365, 4 => 0.51321, 5 => 0.84401,
    6 => 0.61220, 7 => 0.85877, 8 => 0.66993, 9 => 0.87344,
    10 => 0.72014, 11 => 0.88906, 12 => 0.75743
  }.freeze

  def test_constants_and_shape
    assert_equal 0, GSL::MovStat::END_PADZERO
    assert_equal 1, GSL::MovStat::END_PADVALUE
    assert_equal 2, GSL::MovStat::END_TRUNCATE

    symmetric = GSL::MovStat.alloc(5)
    assert_equal 2, symmetric.h
    assert_equal 2, symmetric.j
    assert_equal 5, symmetric.size
    assert_operator symmetric.state_size, :>, 0
    assert_match(/H=2 J=2 K=5/, symmetric.inspect)

    asymmetric = GSL::MovStat.alloc2(1, 3)
    assert_equal 1, asymmetric.h
    assert_equal 3, asymmetric.j
    assert_equal 5, asymmetric.size

    default = GSL::MovStat.alloc2(2, 2)
    explicit = GSL::MovStat.alloc_with_size(0, 2, 2)
    assert_equal default.size, explicit.size
    assert_equal default.state_size, explicit.state_size

    larger = GSL::MovStat.alloc_with_size(default.state_size + 128, 2, 2)
    assert_equal default.state_size + 128, larger.state_size
  end

  def test_alloc_rejects_invalid_windows
    assert_raise(ArgumentError) { GSL::MovStat.alloc(0) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc(2) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc(4) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc(-1) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc(nil) }
    assert_raise(TypeError) { GSL::MovStat.alloc(1.5) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc2(-1, 1) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc2(1, -2) }
    assert_raise(TypeError) { GSL::MovStat.alloc2('1', 1) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc_with_size(-1, 1, 1) }
    assert_raise(ArgumentError) { GSL::MovStat.alloc_with_size(nil, 1, 1) }

    # A one-sample window is a valid odd length.
    one = GSL::MovStat.alloc(1)
    assert_equal 1, one.size
    assert_equal 0, one.h
    assert_equal 0, one.j
  end

  def test_statistics_match_window_definitions
    ends = [
      GSL::MovStat::END_PADZERO,
      GSL::MovStat::END_PADVALUE,
      GSL::MovStat::END_TRUNCATE
    ]
    spans = [[0, 0], [1, 1], [0, 2], [2, 0], [2, 2], [4, 1]]

    ends.each do |endtype|
      spans.each do |h, j|
        ws = GSL::MovStat.alloc2(h, j)
        x = GSL::Vector.alloc(SAMPLES)
        expected = (0...SAMPLES.length).map { |i| window(SAMPLES, i, h, j, endtype) }

        assert_close ws.mean(endtype, x), expected.map { |w| mean(w) }, 1e-9, "mean #{h},#{j},#{endtype}"
        assert_close GSL::MovStat.mean(endtype, x, ws), expected.map { |w| mean(w) }, 1e-9, "class mean"
        assert_close ws.sum(endtype, x), expected.map { |w| w.sum }, 1e-9, "sum #{h},#{j},#{endtype}"
        assert_close ws.min(endtype, x), expected.map(&:min), 1e-12, "min"
        assert_close ws.max(endtype, x), expected.map(&:max), 1e-12, "max"
        assert_close ws.variance(endtype, x), expected.map { |w| variance(w) }, 1e-8, "variance"
        assert_sd ws.sd(endtype, x), ws.variance(endtype, x), expected.map { |w| Math.sqrt(variance(w)) }
        assert_close ws.median(endtype, x), expected.map { |w| median(w) }, 1e-12, "median"
        assert_close ws.qqr(endtype, x, 0.25), expected.map { |w| qqr(w, 0.25) }, 1e-9, "qqr"
        assert_close ws.Sn(endtype, x), expected.map { |w| sn(w) }, 1e-8, "Sn"
        assert_close ws.Qn(endtype, x), expected.map { |w| qn(w) }, 1e-8, "Qn"

        med, mad = ws.mad0(endtype, x)
        assert_close med, expected.map { |w| median(w) }, 1e-12, "mad0 median"
        assert_close mad, expected.map { |w| mad0(w) }, 1e-9, "mad0"

        med, scaled = ws.mad(endtype, x)
        assert_close med, expected.map { |w| median(w) }, 1e-12, "mad median"
        assert_close scaled, expected.map { |w| mad0(w) * MAD_SCALE }, 1e-8, "mad"

        ymin, ymax = ws.minmax(endtype, x)
        assert_close ymin, expected.map(&:min), 1e-12, "minmax min"
        assert_close ymax, expected.map(&:max), 1e-12, "minmax max"
      end
    end
  end

  def test_fill_matches_endpoint_rules
    x = GSL::Vector.alloc(SAMPLES)
    ws = GSL::MovStat.alloc2(2, 1)
    [GSL::MovStat::END_PADZERO, GSL::MovStat::END_PADVALUE, GSL::MovStat::END_TRUNCATE].each do |endtype|
      SAMPLES.length.times do |i|
        from_ws = ws.fill(endtype, x, i).to_a
        from_class = GSL::MovStat.fill(endtype, x, i, 2, 1).to_a
        expected = window(SAMPLES, i, 2, 1, endtype)
        assert_equal expected, from_ws
        assert_equal expected, from_class
      end
    end
  end

  def test_edge_samples_and_empty_input
    ws = GSL::MovStat.alloc(1)
    x = GSL::Vector.alloc(SAMPLES)
    assert_close ws.mean(GSL::MovStat::END_TRUNCATE, x), SAMPLES, 1e-12, "identity mean"
    assert_close ws.variance(GSL::MovStat::END_PADZERO, x), Array.new(SAMPLES.length, 0.0), 1e-12, "n=1 variance"
    assert_close ws.sd(GSL::MovStat::END_PADVALUE, x), Array.new(SAMPLES.length, 0.0), 1e-12, "n=1 sd"
    assert_close ws.Sn(GSL::MovStat::END_PADZERO, x), Array.new(SAMPLES.length, 0.0), 1e-12, "n=1 Sn"
    assert_close ws.Qn(GSL::MovStat::END_PADZERO, x), Array.new(SAMPLES.length, 0.0), 1e-12, "n=1 Qn"

    constant = GSL::Vector.alloc([4.0] * 6)
    wide = GSL::MovStat.alloc(5)
    assert_close wide.Sn(GSL::MovStat::END_PADVALUE, constant), Array.new(6, 0.0), 1e-12, "constant Sn"
    assert_close wide.Qn(GSL::MovStat::END_TRUNCATE, constant), Array.new(6, 0.0), 1e-12, "constant Qn"
    assert_close wide.qqr(GSL::MovStat::END_PADZERO, x_of(SAMPLES), 0.5), Array.new(SAMPLES.length, 0.0), 1e-12, "q=0.5"

    empty = GSL::Vector.alloc(0)
    assert_equal 0, wide.mean(GSL::MovStat::END_PADZERO, empty).size
    assert_raise(ArgumentError) { wide.fill(GSL::MovStat::END_PADZERO, empty, 0) }
  end

  def test_user_function_and_accumulator
    ws = GSL::MovStat.alloc2(1, 2)
    x = GSL::Vector.alloc(SAMPLES)
    endtype = GSL::MovStat::END_TRUNCATE

    via_block = ws.apply(endtype, x) { |win| mean(win) }
    assert_close via_block, ws.mean(endtype, x), 1e-12, "apply mean"

    windows = []
    ws.apply(endtype, x) { |win| windows << win.dup; 0.0 }
    SAMPLES.length.times do |i|
      assert_equal window(SAMPLES, i, 1, 2, endtype), windows[i]
    end

    y = GSL::Vector.alloc(SAMPLES.length)
    returned = ws.apply(endtype, x, y) { |win| win.sum }
    assert_same y, returned
    assert_close y, (0...SAMPLES.length).map { |i| window(SAMPLES, i, 1, 2, endtype).sum }, 1e-9, "apply sum"

    accum = MeanAccum.new
    assert_close ws.apply_accum(endtype, x, accum), ws.mean(endtype, x), 1e-12, "accum mean"
    assert_close ws.apply_accum(GSL::MovStat::END_TRUNCATE, x, MeanAccumNoDelete.new),
                 ws.mean(GSL::MovStat::END_TRUNCATE, x), 1e-12, "accum without delete_oldest"
    assert_close ws.apply_accum(GSL::MovStat::END_PADVALUE, x, MeanAccum.new),
                 ws.mean(GSL::MovStat::END_PADVALUE, x), 1e-12, "accum padvalue"

    range = RangeAccum.new
    y = GSL::Vector.alloc(x.size)
    z = GSL::Vector.alloc(x.size)
    ymin, ymax = ws.apply_accum(endtype, x, range, y, z)
    assert_same y, ymin
    assert_same z, ymax
    assert_close ymin, ws.min(endtype, x), 1e-12, "accum min"
    assert_close ymax, ws.max(endtype, x), 1e-12, "accum max"
  end

  def test_in_place_and_supplied_output
    ws = GSL::MovStat.alloc(3)
    x = GSL::Vector.alloc(SAMPLES)
    endtype = GSL::MovStat::END_PADVALUE
    expected = ws.mean(endtype, x).to_a

    y = GSL::Vector.alloc(SAMPLES.length)
    assert_same y, ws.mean(endtype, x, y)
    assert_close y, expected, 1e-12, "supplied mean"

    z = GSL::Vector.alloc(SAMPLES)
    ws.mean(endtype, z, z)
    assert_close z, expected, 1e-12, "in-place mean"

    med = GSL::Vector.alloc(SAMPLES.length)
    dev = GSL::Vector.alloc(SAMPLES.length)
    pair = ws.mad0(endtype, x, med, dev)
    assert_same med, pair[0]
    assert_same dev, pair[1]
  end

  def test_invalid_arguments
    ws = GSL::MovStat.alloc(3)
    x = GSL::Vector.alloc(SAMPLES)
    short = GSL::Vector.alloc(2)
    endtype = GSL::MovStat::END_PADZERO

    assert_raise(ArgumentError) { ws.mean(nil, x) }
    assert_raise(TypeError) { ws.mean('pad', x) }
    assert_raise(ArgumentError) { ws.mean(3, x) }
    assert_raise(ArgumentError) { ws.mean(-1, x) }
    assert_raise(ArgumentError) { ws.mean(endtype, nil) }
    assert_raise(TypeError) { ws.mean(endtype, 'nope') }
    assert_raise(ArgumentError) { ws.mean(endtype, x, short) }
    assert_raise(ArgumentError) { ws.qqr(endtype, x, -0.01) }
    assert_raise(ArgumentError) { ws.qqr(endtype, x, 0.51) }
    assert_raise(ArgumentError) { ws.qqr(endtype, x, nil) }
    assert_raise(ArgumentError) { ws.fill(endtype, x, -1) }
    assert_raise(ArgumentError) { ws.fill(endtype, x, SAMPLES.length) }
    assert_raise(TypeError) { ws.fill(endtype, x, 1.2) }

    same = GSL::Vector.alloc(SAMPLES.length)
    assert_raise(ArgumentError) { ws.minmax(endtype, x, same, same) }

    tiny = GSL::MovStat.alloc_with_size(1, 1, 1)
    assert_raise(ArgumentError) { tiny.mean(endtype, x) }
    assert_raise(ArgumentError) { tiny.median(endtype, x) }
    assert_raise(ArgumentError) { tiny.Qn(endtype, x) }

    assert_raise(RuntimeError) { ws.apply(endtype, x) { raise 'boom' } }
    assert_close ws.apply(endtype, x) { |win| mean(win) }, ws.mean(endtype, x), 1e-12, "apply after error"
    assert_raise(TypeError) { ws.apply(endtype, x) { |_win| 'nope' } }
    assert_raise(ArgumentError) { ws.apply(endtype, x) }
    assert_raise(TypeError) { ws.apply_accum(endtype, x, Object.new) }
    assert_raise(ArgumentError) { ws.apply_accum(endtype, x, nil) }
    boom = MeanAccum.new
    def boom.insert(_value)
      raise 'accumulator failed'
    end
    assert_raise(RuntimeError) { ws.apply_accum(endtype, x, boom) }
    assert_close ws.mean(endtype, x), (0...SAMPLES.length).map { |i|
      mean(window(SAMPLES, i, ws.h, ws.j, endtype))
    }, 1e-9, "mean after accumulator error"
  end

  def test_workspaces_are_collected
    40.times do
      GSL::MovStat.alloc(3)
      GSL::MovStat.alloc2(1, 2)
      GSL::MovStat.alloc_with_size(32, 1, 1)
    end
    GC.start
  end

  class MeanAccum
    def init(n)
      @n = n
      @buf = []
    end

    def insert(x)
      @buf.shift if @buf.size >= @n
      @buf << x
    end

    def delete_oldest
      @buf.shift
    end

    def get
      @buf.sum / @buf.size.to_f
    end
  end

  class MeanAccumNoDelete
    def init(n)
      @n = n
      @buf = []
    end

    def insert(x)
      @buf.shift if @buf.size >= @n
      @buf << x
    end

    def get
      @buf.sum / @buf.size.to_f
    end
  end

  class RangeAccum
    def init(n)
      @n = n
      @buf = []
    end

    def insert(x)
      @buf.shift if @buf.size >= @n
      @buf << x
    end

    def delete_oldest
      @buf.shift
    end

    def get
      [@buf.min, @buf.max]
    end
  end

  private

  def x_of(values)
    GSL::Vector.alloc(values)
  end

  def assert_close(actual, expected, tol, desc)
    values = actual.respond_to?(:to_a) ? actual.to_a : actual
    targets = expected.respond_to?(:to_a) ? expected.to_a : expected
    assert_equal targets.length, values.length, "#{desc} length"
    targets.each_with_index do |exp, i|
      assert_abs values[i], exp, tol, "#{desc}[#{i}]"
    end
  end

  # A constant window has standard deviation 0. GSL's compensated variance can
  # be a few ulps below zero there, and the square root is then NaN.
  def assert_sd(actual, variance_values, expected)
    values = actual.to_a
    variances = variance_values.to_a
    expected.each_with_index do |exp, i|
      if values[i].nan? && exp.abs <= 1e-12
        assert_abs variances[i], 0.0, 1e-8, "sd[#{i}] NaN from a constant window"
      else
        assert_abs values[i], exp, 1e-8, "sd[#{i}]"
      end
    end
  end

  def window(values, idx, h, j, endtype)
    n = values.length
    if endtype == GSL::MovStat::END_TRUNCATE
      idx1 = [idx - h, 0].max
      idx2 = [idx + j, n - 1].min
    else
      idx1 = idx - h
      idx2 = idx + j
    end
    (idx1..idx2).map do |k|
      if k < 0
        endtype == GSL::MovStat::END_PADZERO ? 0.0 : values[0]
      elsif k >= n
        endtype == GSL::MovStat::END_PADZERO ? 0.0 : values[n - 1]
      else
        values[k]
      end
    end
  end

  def mean(values)
    values.sum / values.length.to_f
  end

  def variance(values)
    return 0.0 if values.length < 2

    m = mean(values)
    values.sum { |v| (v - m)**2 } / (values.length - 1)
  end

  def median(values)
    sorted = values.sort
    n = sorted.length
    if n.odd?
      sorted[n / 2]
    else
      0.5 * (sorted[n / 2 - 1] + sorted[n / 2])
    end
  end

  def quantile(sorted, f)
    return 0.0 if sorted.empty?

    index = f * (sorted.length - 1)
    lhs = index.to_i
    delta = index - lhs
    return sorted[lhs] if lhs == sorted.length - 1

    (1.0 - delta) * sorted[lhs] + delta * sorted[lhs + 1]
  end

  def qqr(values, q)
    sorted = values.sort
    quantile(sorted, 1.0 - q) - quantile(sorted, q)
  end

  def mad0(values)
    m = median(values)
    median(values.map { |v| (v - m).abs })
  end

  def lomed(values)
    sorted = values.sort
    sorted[(sorted.length + 1) / 2 - 1]
  end

  def sn(values)
    n = values.length
    return 0.0 if n < 2

    meds = (0...n).map do |i|
      diffs = (0...n).reject { |j| j == i }.map { |j| (values[i] - values[j]).abs }
      lomed(diffs)
    end
    cn = SN_CN[n] || 1.0
    cn = n / (n - 0.9) if n > 9 && n.odd?
    SN_SCALE * cn * lomed(meds)
  end

  def qn(values)
    n = values.length
    return 0.0 if n < 2

    h = n / 2 + 1
    k = h * (h - 1) / 2
    diffs = []
    (0...n).each do |i|
      ((i + 1)...n).each { |j| diffs << (values[i] - values[j]).abs }
    end
    diffs.sort!
    dn = QN_DN[n]
    if dn.nil?
      dn = if n.odd?
             1.60188 + (-2.1284 - 5.172 / n) / n
           else
             3.67561 + (1.9654 + (6.987 - 77.0 / n) / n) / n
           end
      dn = 1.0 / (dn / n + 1.0)
    end
    QN_SCALE * dn * diffs[k - 1]
  end
end
