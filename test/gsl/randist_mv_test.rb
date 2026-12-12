require 'test_helper'

class RandistMultivariateTest < GSL::TestCase
  def self.gsl_at_least?(major, minor)
    maj, min, = GSL::GSL_VERSION.split('.').map(&:to_i)
    maj > major || (maj == major && min >= minor)
  end

  def setup
    @rng = GSL::Rng.alloc
    @rng.set(7)
  end

  def test_multivariate_gaussian
    omit 'multivariate Gaussian requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    mu = GSL::Vector[0.0, 0.0]
    factor = GSL::Matrix.eye(2)
    origin = GSL::Vector[0.0, 0.0]
    expected = 1.0 / (2.0 * Math::PI)
    assert_abs GSL::Ran.multivariate_gaussian_pdf(origin, mu, factor), expected, 1e-12, 'density at the mean'
    assert_abs GSL::Ran.multivariate_gaussian_log_pdf(origin, mu, factor), Math.log(expected), 1e-12, 'log density'

    shifted = GSL::Vector[1.0, 0.0]
    log_density = -0.5 - Math.log(2.0 * Math::PI)
    assert_abs GSL::Ran.multivariate_gaussian_log_pdf(shifted, mu, factor), log_density, 1e-12, 'shifted log density'
    assert_abs GSL::Ran.multivariate_gaussian_pdf(shifted, mu, factor), Math.exp(log_density), 1e-12, 'shifted density'

    mean = GSL::Vector[1.0, -2.0]
    first = @rng.multivariate_gaussian(mean, factor)
    assert_instance_of GSL::Vector, first
    assert_equal 2, first.size
    assert first.to_a.all? { |value| value.finite? }

    copy = GSL::Rng.alloc
    copy.set(7)
    again = GSL::Ran.multivariate_gaussian(copy, mean, factor)
    assert_equal first.to_a, again.to_a
  end

  def test_multivariate_gaussian_estimates
    omit 'multivariate Gaussian requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    rows = [
      [4.348817, 4.711934],
      [2.995049, 1.190864],
      [-3.793431, -1.357363]
    ]
    samples = GSL::Matrix[
      [4.348817, 4.711934],
      [2.995049, 1.190864],
      [-3.793431, -1.357363]
    ]
    mean = GSL::Ran.multivariate_gaussian_mean(samples)
    expected_mean = rows.transpose.map { |column| column.sum / column.length }
    expected_mean.each_with_index do |value, index|
      assert_abs mean[index], value, 1e-9, "mean[#{index}]"
    end

    covariance = GSL::Ran.multivariate_gaussian_vcov(samples)
    xs = rows.map(&:first)
    ys = rows.map(&:last)
    assert_abs covariance[0, 0], sample_variance(xs), 1e-9, 'variance 0'
    assert_abs covariance[1, 1], sample_variance(ys), 1e-9, 'variance 1'
    assert_abs covariance[0, 1], sample_covariance(xs, ys), 1e-9, 'covariance'
    assert_abs covariance[1, 0], covariance[0, 1], 1e-15, 'symmetric covariance'
  end

  def test_multivariate_gaussian_rejects_bad_shapes
    omit 'multivariate Gaussian requires GSL 2.2' unless self.class.gsl_at_least?(2, 2)

    mu = GSL::Vector[0.0, 0.0]
    factor = GSL::Matrix.eye(2)
    assert_raise(ArgumentError) { @rng.multivariate_gaussian(GSL::Vector[0.0], factor) }
    assert_raise(ArgumentError) { GSL::Ran.multivariate_gaussian_pdf(mu, GSL::Vector[0.0], factor) }
    assert_raise(TypeError) { @rng.multivariate_gaussian(mu, mu) }
    assert_raise(ArgumentError) { @rng.multivariate_gaussian(mu, GSL::Matrix.alloc(2, 3)) }
    assert_raise(ArgumentError) { GSL::Ran.multivariate_gaussian_vcov(GSL::Matrix[[1.0, 2.0]]) }

    singular = GSL::Matrix.eye(2)
    singular[1, 1] = 0.0
    assert_raise(ArgumentError) { GSL::Ran.multivariate_gaussian_log_pdf(mu, mu, singular) }
    assert_raise(ArgumentError) { @rng.multivariate_gaussian }
  end

  def test_wishart
    omit 'Wishart requires GSL 2.5' unless self.class.gsl_at_least?(2, 5)

    factor = GSL::Matrix.eye(2)
    draw = @rng.wishart(4.0, factor)
    assert_instance_of GSL::Matrix, draw
    assert_equal 2, draw.size1
    assert_equal 2, draw.size2
    assert_abs draw[0, 1], draw[1, 0], 1e-12, 'symmetric draw'
    draw.clone.cholesky_decomp

    same = GSL::Rng.alloc
    same.set(7)
    assert_equal draw.to_a, GSL::Ran.wishart(same, 4.0, factor).to_a

    # Reference values from the GSL Wishart pdf test (MCMCpack dwish).
    scale = GSL::Matrix[[1.0, 0.3], [0.3, 1.0]].clone.cholesky_decomp
    matrix = GSL::Matrix[[2.213322, 1.453357], [1.453357, 3.285779]]
    root = matrix.clone.cholesky_decomp
    pdf = GSL::Ran.wishart_pdf(matrix, root, 3.0, scale)
    assert_abs pdf, 0.007212687778224, 1e-12, 'wishart pdf'
    assert_abs GSL::Ran.wishart_log_pdf(matrix, root, 3.0, scale), -4.931913612377813, 1e-9, 'wishart log pdf'
    assert_abs Math.log(pdf), GSL::Ran.wishart_log_pdf(matrix, root, 3.0, scale), 1e-12, 'pdf matches log pdf'
  end

  def test_wishart_rejects_bad_input
    omit 'Wishart requires GSL 2.5' unless self.class.gsl_at_least?(2, 5)

    factor = GSL::Matrix.eye(2)
    assert_raise(ArgumentError) { @rng.wishart(1.0, factor) }
    assert_raise(ArgumentError) { @rng.wishart(Float::NAN, factor) }
    assert_raise(ArgumentError) { GSL::Ran.wishart_pdf(factor, GSL::Matrix.eye(1), 4.0, factor) }
    assert_raise(TypeError) { @rng.wishart(4.0, GSL::Vector[1.0, 0.0]) }

    negative = GSL::Matrix.eye(2)
    negative[0, 0] = -1.0
    assert_raise(ArgumentError) { @rng.wishart(4.0, negative) }
  end

  def test_absent_on_older_gsl
    vector = GSL::Vector[0.0, 0.0]
    factor = GSL::Matrix.eye(2)
    unless self.class.gsl_at_least?(2, 2)
      refute_respond_to @rng, :multivariate_gaussian
      refute_respond_to GSL::Ran, :multivariate_gaussian_pdf
    end
    unless self.class.gsl_at_least?(2, 5)
      refute_respond_to @rng, :wishart
      refute_respond_to GSL::Ran, :wishart_pdf
      refute_respond_to GSL::Ran, :wishart_log_pdf
    end
    assert vector
    assert factor
  end

  private

  def sample_variance(values)
    mean = values.sum / values.length
    values.sum { |value| (value - mean)**2 } / (values.length - 1)
  end

  def sample_covariance(left, right)
    left_mean = left.sum / left.length
    right_mean = right.sum / right.length
    left.zip(right).sum { |x, y| (x - left_mean) * (y - right_mean) } / (left.length - 1)
  end
end
