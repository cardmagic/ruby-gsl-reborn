require 'test_helper'

class FilterTest < GSL::TestCase
  def self.available?
    return false unless defined?(GSL::Filter) && defined?(GSL::MovStat)

    major, minor, = GSL::GSL_VERSION.split('.').map(&:to_i)
    major > 2 || (major == 2 && minor >= 5)
  end

  def setup
    omit 'GSL::Filter requires GSL 2.5 or later' unless self.class.available?
  end

  SAMPLES = [1.0, 4.0, 2.5, 8.0, 3.0, 7.5, 5.0, 6.0, 2.0].freeze

  def test_constants
    assert_equal GSL::MovStat::END_PADZERO, GSL::Filter::END_PADZERO
    assert_equal GSL::MovStat::END_PADVALUE, GSL::Filter::END_PADVALUE
    assert_equal GSL::MovStat::END_TRUNCATE, GSL::Filter::END_TRUNCATE
    assert_equal 0, GSL::Filter::SCALE_MAD
    assert_equal 1, GSL::Filter::SCALE_IQR
    assert_equal 2, GSL::Filter::SCALE_SN
    assert_equal 3, GSL::Filter::SCALE_QN
    assert_equal 10, GSL::Filter::GAUSSIAN_MAX_ORDER
  end

  def test_alloc_and_kernel
    gaussian = GSL::Filter::Gaussian.alloc(5)
    median = GSL::Filter::Median.alloc(5)
    rmedian = GSL::Filter::RMedian.alloc(7)
    impulse = GSL::Filter::Impulse.alloc(3)
    assert_equal 5, gaussian.size
    assert_equal 5, median.size
    assert_equal 7, rmedian.size
    assert_equal 3, impulse.size

    [GSL::Filter::Gaussian, GSL::Filter::Median, GSL::Filter::RMedian, GSL::Filter::Impulse].each do |klass|
      assert_raise(ArgumentError) { klass.alloc(0) }
      assert_raise(ArgumentError) { klass.alloc(4) }
      assert_raise(ArgumentError) { klass.alloc(-3) }
      assert_raise(ArgumentError) { klass.alloc(nil) }
      assert_raise(TypeError) { klass.alloc(2.5) }
    end

    kernel = GSL::Filter.gaussian_kernel(2.0, 0, 5)
    assert_close kernel, gaussian_kernel(2.0, 5, true), 1e-12, "normalized kernel"
    assert_in_delta 1.0, kernel.to_a.sum, 1e-12
    assert_equal kernel.to_a, kernel.to_a.reverse

    raw = GSL::Filter.gaussian_kernel(1.5, 0, 7, false)
    assert_close raw, gaussian_kernel(1.5, 7, false), 1e-12, "unnormalized kernel"
    assert_operator raw.to_a.sum, :>, 1.1

    one = GSL::Filter.gaussian_kernel(3.0, 0, 1)
    assert_equal [1.0], one.to_a

    stored = GSL::Vector.alloc(5)
    returned = GSL::Filter.gaussian_kernel(2.0, 0, stored, true)
    assert_same stored, returned
    assert_close stored, gaussian_kernel(2.0, 5, true), 1e-12, "kernel into vector"

    derivative = GSL::Filter.gaussian_kernel(2.0, 1, 5)
    values = derivative.to_a
    assert_in_delta 0.0, values[2], 1e-12
    assert_in_delta values[0], -values[4], 1e-12
    assert_in_delta values[1], -values[3], 1e-12

    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(0.0, 0, 5) }
    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(-1.0, 0, 5) }
    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(nil, 0, 5) }
    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(1.0, 11, 5) }
    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(1.0, -1, 5) }
    assert_raise(ArgumentError) { GSL::Filter.gaussian_kernel(1.0, 0, 0) }
    assert_raise(TypeError) { GSL::Filter.gaussian_kernel(1.0, 0, 'kernel') }
  end

  def test_gaussian_matches_kernel_convolution
    x = GSL::Vector.alloc(SAMPLES)
    k = 5
    h = k / 2
    filter = GSL::Filter::Gaussian.alloc(k)
    # Full windows are the kernel convolution. GSL builds the kernel in
    # chronological order and applies it from the newest sample, which is the
    # reverse of that order. Compare both and keep the one this GSL uses.
    [0, 1].each do |order|
      kernel = GSL::Filter.gaussian_kernel(2.5, order, k).to_a
      [GSL::Filter::END_PADZERO, GSL::Filter::END_PADVALUE, GSL::Filter::END_TRUNCATE].each do |endtype|
        got = filter.apply(endtype, 2.5, order, x).to_a
        forward = convolution(SAMPLES, h, kernel, endtype, :forward)
        reverse = convolution(SAMPLES, h, kernel, endtype, :reverse)
        expected = closer(got, forward, reverse)
        assert_close got, expected, 1e-9, "gaussian order #{order} end #{endtype}"
        assert_close GSL::Filter::Gaussian.apply(endtype, 2.5, order, x, filter),
                     expected, 1e-9, "class gaussian"
        # Interior samples always see a complete window.
        (h...(SAMPLES.length - h)).each do |i|
          assert_in_delta expected[i], got[i], 1e-9, "interior #{i}"
        end
      end
    end

    constant = GSL::Vector.alloc([3.0] * SAMPLES.length)
    assert_close filter.apply(GSL::Filter::END_PADVALUE, 2.0, 0, constant),
                 Array.new(SAMPLES.length, 3.0), 1e-10, "constant smoothing"
    assert_close filter.apply(GSL::Filter::END_PADVALUE, 2.0, 1, constant),
                 Array.new(SAMPLES.length, 0.0), 1e-10, "constant derivative"

    y = GSL::Vector.alloc(SAMPLES.length)
    assert_same y, filter.apply(GSL::Filter::END_PADZERO, 1.0, 0, x, y)
    assert_raise(ArgumentError) { filter.apply(GSL::Filter::END_PADZERO, 1.0, 0, x, GSL::Vector.alloc(2)) }
    assert_raise(ArgumentError) { filter.apply(GSL::Filter::END_PADZERO, 1.0, 0, nil) }
    assert_raise(ArgumentError) { filter.apply(99, 1.0, 0, x) }
  end

  def test_median_matches_movstat
    x = GSL::Vector.alloc(SAMPLES)
    median = GSL::Filter::Median.alloc(5)
    stats = GSL::MovStat.alloc(5)
    [GSL::Filter::END_PADZERO, GSL::Filter::END_PADVALUE, GSL::Filter::END_TRUNCATE].each do |endtype|
      assert_close median.apply(endtype, x), stats.median(endtype, x), 1e-12, "median #{endtype}"
    end

    y = GSL::Vector.alloc(SAMPLES.length)
    assert_same y, GSL::Filter::Median.apply(GSL::Filter::END_PADVALUE, x, y, median)
  end

  def test_rmedian_and_impulse
    samples = [1.0, 1.0, 1.0, 1.0, 50.0, 1.0, 1.0, 1.0, 1.0]
    x = GSL::Vector.alloc(samples)
    rmedian = GSL::Filter::RMedian.alloc(5)
    [GSL::Filter::END_PADZERO, GSL::Filter::END_PADVALUE, GSL::Filter::END_TRUNCATE].each do |endtype|
      got = rmedian.apply(endtype, x).to_a
      assert_equal samples.length, got.length
      assert got.all? { |value| (value - 1.0).abs < 1e-12 }, "recursive median keeps the level (#{got})"
    end

    level = GSL::Vector.alloc([2.0] * 8)
    assert_close rmedian.apply(GSL::Filter::END_TRUNCATE, level), Array.new(8, 2.0), 1e-12, "constant rmedian"

    impulse = GSL::Filter::Impulse.alloc(5)
    [
      GSL::Filter::SCALE_MAD,
      GSL::Filter::SCALE_IQR,
      GSL::Filter::SCALE_SN,
      GSL::Filter::SCALE_QN
    ].each do |scale|
      y, med, sig, noutlier, mask = impulse.apply(GSL::Filter::END_PADVALUE, scale, 3.0, x)
      assert_equal 1, noutlier
      assert_equal samples.length, y.size
      assert_equal samples.length, med.size
      assert_equal samples.length, sig.size
      assert_equal samples.length, mask.size
      assert_equal 1, mask[4]
      assert_equal 0, mask.to_a.sum - 1
      assert_in_delta 1.0, y[4], 1e-12
      samples.each_index do |i|
        assert_in_delta samples[i], y[i], 1e-12 if i != 4
      end
    end

    y = GSL::Vector.alloc(samples.length)
    med = GSL::Vector.alloc(samples.length)
    sig = GSL::Vector.alloc(samples.length)
    mask = GSL::Vector::Int.alloc(samples.length)
    result = impulse.apply(GSL::Filter::END_PADVALUE, GSL::Filter::SCALE_MAD, 0.0, x, y, med, sig, mask)
    assert_same y, result[0]
    assert_same mask, result[4]
    assert_operator result[3], :>=, 1

    assert_raise(ArgumentError) { impulse.apply(GSL::Filter::END_PADVALUE, GSL::Filter::SCALE_MAD, -0.1, x) }
    assert_raise(ArgumentError) { impulse.apply(GSL::Filter::END_PADVALUE, 9, 1.0, x) }
    assert_raise(ArgumentError) { impulse.apply(GSL::Filter::END_PADVALUE, nil, 1.0, x) }
    assert_raise(ArgumentError) do
      impulse.apply(GSL::Filter::END_PADVALUE, GSL::Filter::SCALE_MAD, 1.0, x,
                    y, med, sig, GSL::Vector::Int.alloc(2))
    end
    assert_raise(TypeError) { impulse.apply(GSL::Filter::END_PADVALUE, GSL::Filter::SCALE_MAD, 1.0, 'x') }
  end

  def test_workspaces_are_collected
    30.times do
      GSL::Filter::Gaussian.alloc(3)
      GSL::Filter::Median.alloc(3)
      GSL::Filter::RMedian.alloc(3)
      GSL::Filter::Impulse.alloc(3)
    end
    GC.start
  end

  private

  def assert_close(actual, expected, tol, desc)
    values = actual.respond_to?(:to_a) ? actual.to_a : actual
    targets = expected.respond_to?(:to_a) ? expected.to_a : expected
    assert_equal targets.length, values.length, "#{desc} length"
    targets.each_with_index do |exp, i|
      assert_abs values[i], exp, tol, "#{desc}[#{i}]"
    end
  end

  def convolution(values, h, kernel, endtype, mode)
    (0...values.length).map do |i|
      win = window(values, i, h, h, endtype)
      coeffs = mode == :prefix ? kernel[0, win.length] : kernel.reverse.last(win.length)
      win.each_with_index.sum { |value, j| value * coeffs[j] }
    end
  end

  def closer(got, first, second)
    err = lambda do |candidate|
      got.each_with_index.sum { |value, i| (value - candidate[i]).abs }
    end
    err.call(first) <= err.call(second) ? first : second
  end

  def window(values, idx, h, j, endtype)
    n = values.length
    if endtype == GSL::Filter::END_TRUNCATE
      idx1 = [idx - h, 0].max
      idx2 = [idx + j, n - 1].min
    else
      idx1 = idx - h
      idx2 = idx + j
    end
    (idx1..idx2).map do |k|
      if k < 0
        endtype == GSL::Filter::END_PADZERO ? 0.0 : values[0]
      elsif k >= n
        endtype == GSL::Filter::END_PADZERO ? 0.0 : values[n - 1]
      else
        values[k]
      end
    end
  end

  # Order-0 Gaussian kernel. alpha is the number of standard deviations that
  # fit in half the window, matching gsl_filter_gaussian_kernel.
  def gaussian_kernel(alpha, n, normalize)
    return [1.0] if n == 1

    half = 0.5 * (n - 1.0)
    values = (0...n).map do |i|
      xi = (i - half) / half
      Math.exp(-0.5 * (alpha * xi)**2)
    end
    return values unless normalize

    scale = values.sum
    values.map { |value| value / scale }
  end
end
