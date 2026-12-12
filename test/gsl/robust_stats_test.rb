require 'test_helper'

# Robust statistics are compiled only for GSL 2.5 and later.
class RobustStatsTest < GSL::TestCase
  MAD_SCALE = 1.482602218505602

  def self.gsl_at_least?(major, minor)
    maj, min, = GSL::GSL_VERSION.split('.').map(&:to_i)
    maj > major || (maj == major && min >= minor)
  end

  def setup
    omit 'robust statistics require GSL 2.5 or later' unless self.class.gsl_at_least?(2, 5)
  end

  def test_methods_follow_the_linked_gsl
    vector = GSL::Vector[1.0]
    if self.class.gsl_at_least?(2, 5)
      assert_respond_to GSL::Stats, :median
      assert_respond_to GSL::Stats, :select
      assert_respond_to GSL::Stats, :mad
      assert_respond_to GSL::Stats, :mad0
      assert_respond_to vector, :stats_median
      assert_respond_to vector, :mad
    else
      refute_respond_to GSL::Stats, :mad
      refute_respond_to vector, :mad
    end
  end

  def test_median_and_select_do_not_mutate
    values = [3.0, 1.0, 4.0, 1.0, 5.0, 9.0]
    vector = GSL::Vector.alloc(values)
    assert_abs GSL::Stats.median(vector), 3.5, 1e-12, 'stats median'
    assert_abs vector.stats_median, 3.5, 1e-12, 'vector stats_median'
    assert_abs vector.median, 3.5, 1e-12, 'sort-based median agrees'
    assert_equal values, vector.to_a

    assert_abs GSL::Stats.select(vector, 0), 1.0, 1e-12, 'smallest'
    assert_abs vector.stats_select(3), 4.0, 1e-12, 'fourth'
    assert_abs GSL::Stats.select(vector, 5), 9.0, 1e-12, 'largest'
    assert_equal values, vector.to_a
  end

  def test_column_view_is_not_rearranged
    matrix = GSL::Matrix[[1.0, 10.0], [3.0, 30.0], [2.0, 20.0]]
    column = matrix.column(0)
    assert_abs GSL::Stats.median(column), 2.0, 1e-12, 'column median'
    assert_abs column.stats_select(0), 1.0, 1e-12, 'column minimum'
    assert_abs column.stats_select(2), 3.0, 1e-12, 'column maximum'
    assert_abs matrix[0, 0], 1.0, 0.0, 'matrix unchanged'
    assert_abs matrix[1, 0], 3.0, 0.0, 'matrix unchanged'
    assert_abs matrix[2, 0], 2.0, 0.0, 'matrix unchanged'
    assert_abs column.mad0, 1.0, 1e-12, 'column mad0'
    assert_abs matrix[1, 0], 3.0, 0.0, 'mad leaves the column'
  end

  def test_mad_scale_and_reference_values
    vector = GSL::Vector.alloc((1..10).to_a)
    assert_abs GSL::Stats.mad0(vector), 2.5, 1e-12, 'mad0'
    assert_abs vector.mad0, 2.5, 1e-12, 'vector mad0'
    assert_abs GSL::Stats.mad(vector), 2.5 * MAD_SCALE, 1e-12, 'mad'
    assert_abs vector.mad, GSL::Stats.mad0(vector) * MAD_SCALE, 1e-12, 'mad scale'
    assert_equal (1..10).to_a, vector.to_a
  end

  def test_sorted_scale_estimates
    pair = GSL::Vector[0.0, 1.0]
    decade = GSL::Vector.alloc((1..10).to_a)
    assert_abs pair.Sn_from_sorted_data, 0.8861018, 1e-12, 'Sn n=2'
    assert_abs GSL::Stats.Qn_from_sorted_data(pair), 0.88622687384, 1e-12, 'Qn n=2'
    assert_abs decade.Sn_from_sorted_data, 3.5778, 1e-12, 'Sn n=10'
    assert_abs GSL::Stats.Qn_from_sorted_data(decade), 3.1961829592, 1e-9, 'Qn n=10'

    one = GSL::Vector[3.5]
    assert_abs one.Sn_from_sorted_data, 0.0, 1e-12, 'Sn of one sample'
    assert_abs one.Qn_from_sorted_data, 0.0, 1e-12, 'Qn of one sample'
    assert_abs one.mad, 0.0, 1e-12, 'mad of one sample'
    assert_abs one.stats_median, 3.5, 1e-12, 'median of one sample'
  end

  def test_gastwirth_and_trimmed_mean
    sorted = [1.0, 2.0, 4.0, 8.0, 16.0]
    vector = GSL::Vector.alloc(sorted)
    assert_abs vector.gastwirth_from_sorted_data, gastwirth(sorted), 1e-12, 'gastwirth'
    assert_abs GSL::Stats.gastwirth_from_sorted_data(vector), gastwirth(sorted), 1e-12, 'module gastwirth'

    trimmed = GSL::Vector[1.0, 2.0, 3.0, 10.0]
    assert_abs trimmed.trmean_from_sorted_data(0.25), 2.5, 1e-12, 'trimmed mean'
    assert_abs GSL::Stats.trmean_from_sorted_data(trimmed, 0.0), 4.0, 1e-12, 'untrimmed mean'
    assert_abs trimmed.trmean_from_sorted_data(0.5), 2.5, 1e-12, 'trim of one half is the median'
  end

  def test_rejects_bad_input
    empty = GSL::Vector.alloc(0)
    unsorted = GSL::Vector[1.0, 3.0, 2.0]
    values = [1.0, 3.0, 2.0]
    sorted = GSL::Vector[1.0, 2.0, 3.0]

    assert_raise(ArgumentError) { GSL::Stats.median(empty) }
    assert_raise(ArgumentError) { empty.stats_select(0) }
    assert_raise(ArgumentError) { empty.mad }
    assert_raise(ArgumentError) { empty.Sn_from_sorted_data }
    assert_raise(ArgumentError) { GSL::Stats.Qn_from_sorted_data(empty) }
    assert_raise(ArgumentError) { empty.gastwirth_from_sorted_data }
    assert_raise(ArgumentError) { empty.trmean_from_sorted_data(0.0) }

    assert_raise(ArgumentError) { unsorted.Sn_from_sorted_data }
    assert_raise(ArgumentError) { GSL::Stats.Qn_from_sorted_data(unsorted) }
    assert_raise(ArgumentError) { unsorted.gastwirth_from_sorted_data }
    assert_raise(ArgumentError) { unsorted.trmean_from_sorted_data(0.1) }
    assert_equal values, unsorted.to_a

    nan = GSL::Vector[1.0, Float::NAN, 2.0]
    assert_raise(ArgumentError) { nan.Sn_from_sorted_data }

    assert_raise(ArgumentError) { sorted.stats_select(-1) }
    assert_raise(ArgumentError) { sorted.stats_select(3) }
    assert_raise(TypeError) { sorted.stats_select(1.5) }
    assert_raise(ArgumentError) { sorted.trmean_from_sorted_data(-0.1) }
    assert_raise(ArgumentError) { GSL::Stats.trmean_from_sorted_data(sorted, Float::NAN) }
    assert_raise(TypeError) { GSL::Stats.median('nope') }
    assert_raise(ArgumentError) { GSL::Stats.select(sorted) }
    assert_raise(ArgumentError) { sorted.stats_median(1) }
  end

  private

  def quantile_sorted(sorted, fraction)
    index = fraction * (sorted.length - 1)
    lhs = index.floor
    delta = index - lhs
    return sorted[lhs] if lhs >= sorted.length - 1

    (1.0 - delta) * sorted[lhs] + delta * sorted[lhs + 1]
  end

  def gastwirth(sorted)
    0.3 * quantile_sorted(sorted, 1.0 / 3.0) +
      0.4 * quantile_sorted(sorted, 0.5) +
      0.3 * quantile_sorted(sorted, 2.0 / 3.0)
  end
end

unless RobustStatsTest.gsl_at_least?(2, 5)
  class RobustStatsAbsentTest < GSL::TestCase
    def test_robust_statistics_are_absent
      refute_respond_to GSL::Stats, :mad
      refute_respond_to GSL::Stats, :select
      refute_respond_to GSL::Vector[1.0], :stats_median
    end
  end
end
