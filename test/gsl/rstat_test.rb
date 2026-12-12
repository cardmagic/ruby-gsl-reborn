require 'test_helper'

class RStatTest < GSL::TestCase
  SAMPLES = [1.0, 2.0, 3.0, 4.0, 5.0].freeze

  def self.gsl_at_least?(major, minor)
    maj, min, = GSL::GSL_VERSION.split('.').map(&:to_i)
    maj > major || (maj == major && min >= minor)
  end

  def setup
    omit 'GSL::RStat requires GSL 2.2 or later' unless defined?(GSL::RStat)
  end

  def test_running_moments
    stats = GSL::RStat.alloc
    assert_equal 0, stats.n
    assert_abs stats.mean, 0.0, 1e-15, 'empty mean'
    assert_abs stats.variance, 0.0, 1e-15, 'empty variance'
    assert_raise(ArgumentError) { stats.median }

    assert_same stats, stats.add(1.0)
    stats.add(GSL::Vector[2.0, 3.0, 4.0, 5.0])
    assert_equal 5, stats.n
    assert_abs stats.min, 1.0, 1e-15, 'min'
    assert_abs stats.max, 5.0, 1e-15, 'max'
    assert_abs stats.mean, 3.0, 1e-12, 'mean'
    assert_abs stats.variance, 2.5, 1e-12, 'variance'
    assert_abs stats.sd, Math.sqrt(2.5), 1e-12, 'sd'
    assert_abs stats.sd_mean, Math.sqrt(2.5 / 5.0), 1e-12, 'sd of the mean'
    assert_abs stats.rms, Math.sqrt(11.0), 1e-12, 'rms'
    assert_abs stats.median, 3.0, 1e-12, 'median'
    assert_abs stats.skew, GSL::Stats.skew(GSL::Vector.alloc(SAMPLES)), 1e-9, 'skew'
    assert_abs stats.kurtosis, GSL::Stats.kurtosis(GSL::Vector.alloc(SAMPLES)), 1e-9, 'kurtosis'

    if self.class.gsl_at_least?(2, 8)
      assert_respond_to stats, :norm
      assert_abs stats.norm, Math.sqrt(SAMPLES.sum { |value| value * value }), 1e-12, 'norm'
    else
      refute_respond_to stats, :norm
    end
  end

  def test_reset_and_validation
    stats = GSL::RStat.alloc
    stats.add(GSL::Vector.alloc(SAMPLES))
    assert_same stats, stats.reset
    assert_equal 0, stats.n
    assert_abs stats.mean, 0.0, 1e-15, 'reset mean'
    assert_raise(ArgumentError) { stats.median }

    stats.add(4.0)
    assert_equal 1, stats.n
    assert_abs stats.mean, 4.0, 1e-15, 'mean after reset'
    assert_abs stats.median, 4.0, 1e-12, 'median of one sample'

    before = stats.n
    assert_raise(ArgumentError) { stats.add(Float::NAN) }
    assert_raise(ArgumentError) { stats.add(Float::INFINITY) }
    assert_raise(ArgumentError) { stats.add(GSL::Vector[1.0, Float::NAN]) }
    assert_equal before, stats.n
    assert_raise(TypeError) { stats.add('nope') }
  end

  def test_quantile_workspace
    quantile = GSL::RStat::Quantile.alloc(0.5)
    assert_equal 0, quantile.n
    assert_raise(ArgumentError) { quantile.get }
    quantile.add(GSL::Vector.alloc(SAMPLES))
    assert_equal 5, quantile.n
    assert_abs quantile.get, 3.0, 1e-12, 'exact median of five samples'
    assert_same quantile, quantile.reset
    assert_equal 0, quantile.n

    assert_raise(ArgumentError) { GSL::RStat::Quantile.alloc(0.0) }
    assert_raise(ArgumentError) { GSL::RStat::Quantile.alloc(1.0) }
    assert_raise(ArgumentError) { GSL::RStat::Quantile.alloc(-0.1) }
    assert_raise(ArgumentError) { GSL::RStat::Quantile.alloc(1.1) }
    assert_raise(TypeError) { GSL::RStat::Quantile.alloc(nil) }
  end

  def test_gsl_29_estimates
    stats = fill(GSL::RStat.alloc)
    if self.class.gsl_at_least?(2, 9)
      assert_respond_to stats, :quantile
      assert_respond_to stats, :mad
      assert_respond_to stats, :mad0
      assert_respond_to stats, :cdf
      assert_respond_to stats, :merge
      assert_respond_to GSL::RStat, :alloc2

      assert_abs stats.quantile(0.0), 1.0, 1e-12, 'minimum quantile'
      assert_abs stats.quantile(1.0), 5.0, 1e-12, 'maximum quantile'
      assert_abs stats.quantile(0.5), 3.0, 1e-12, 'median quantile'
      assert_abs stats.mad0, 1.0, 1e-12, 'mad0'
      assert_abs stats.mad, 1.482602218505602, 1e-12, 'mad'
      assert_abs stats.cdf(3.0), 0.6, 1e-12, 'cdf'
      assert_abs stats.cdf(0.0), 0.0, 1e-12, 'cdf below the data'
      assert_abs stats.cdf(9.0), 1.0, 1e-12, 'cdf above the data'
      assert_raise(ArgumentError) { stats.quantile(-0.01) }
      assert_raise(ArgumentError) { stats.quantile(1.01) }
      assert_raise(ArgumentError) { GSL::RStat.alloc2(7) }
      assert_raise(TypeError) { GSL::RStat.alloc2(8.5) }

      coarse = GSL::RStat.alloc2(8)
      assert_raise(ArgumentError) { stats.merge(coarse) }
      assert_raise(ArgumentError) { stats.merge(stats) }

      left = fill(GSL::RStat.alloc)
      right = GSL::RStat.alloc
      right.add(GSL::Vector[6.0, 7.0])
      left.merge(right)
      assert_equal 7, left.n
      assert_abs left.mean, 4.0, 1e-12, 'merged mean'
      assert_equal 2, right.n
    else
      refute_respond_to stats, :quantile
      refute_respond_to stats, :mad
      refute_respond_to stats, :cdf
      refute_respond_to stats, :merge
      refute_respond_to GSL::RStat, :alloc2
      refute defined?(GSL::WRStat)
    end
  end

  def test_weighted_running_statistics
    omit 'GSL::WRStat requires GSL 2.9' unless self.class.gsl_at_least?(2, 9)

    weighted = GSL::WRStat.alloc
    assert_equal 0, weighted.n
    assert_raise(ArgumentError) { weighted.median }
    weighted.add(1.0, 1.0)
    weighted.add(1.0, 2.0)
    weighted.add(1.0, 3.0)
    weighted.add(1.0, 4.0)
    weighted.add(1.0, 5.0)
    plain = fill(GSL::RStat.alloc)
    assert_abs weighted.mean, plain.mean, 1e-12, 'unit-weight mean'
    assert_abs weighted.variance, plain.variance, 1e-12, 'unit-weight variance'
    assert_abs weighted.neff, 5.0, 1e-12, 'equal weights'

    pair = GSL::WRStat.alloc
    pair.add(1.0, 1.0)
    pair.add(3.0, 5.0)
    assert_abs pair.mean, 4.0, 1e-12, 'weighted mean'
    assert_abs pair.variance, 8.0, 1e-12, 'weighted variance'
    assert_abs pair.neff, 1.6, 1e-12, 'effective sample size'
    assert_abs pair.min, 1.0, 1e-15, 'weighted min'
    assert_abs pair.max, 5.0, 1e-15, 'weighted max'
    assert_abs pair.median, 5.0, 1e-12, 'weighted median'
    assert_abs pair.quantile(0.0), 1.0, 1e-12, 'weighted minimum quantile'

    assert_raise(ArgumentError) { pair.add(-0.1, 1.0) }
    assert_raise(ArgumentError) { pair.add(Float::NAN, 1.0) }
    assert_raise(ArgumentError) { pair.add(1.0, Float::INFINITY) }
    assert_equal 2, pair.n

    other = GSL::WRStat.alloc2(8)
    assert_raise(ArgumentError) { pair.merge(other) }
    assert_raise(ArgumentError) { pair.merge(pair) }
    same = GSL::WRStat.alloc
    same.add(1.0, 9.0)
    pair.merge(same)
    assert_equal 3, pair.n
    assert_same pair, pair.reset
    assert_equal 0, pair.n
  end

  def test_workspaces_are_collected
    40.times do
      GSL::RStat.alloc
      GSL::RStat::Quantile.alloc(0.25)
      GSL::WRStat.alloc if self.class.gsl_at_least?(2, 9)
    end
    GC.start
  end

  private

  def fill(stats)
    stats.add(GSL::Vector.alloc(SAMPLES))
    stats
  end
end

unless defined?(GSL::RStat)
  class RStatAbsentTest < GSL::TestCase
    def test_running_statistics_are_absent
      refute defined?(GSL::RStat)
      refute defined?(GSL::WRStat)
    end
  end
end
