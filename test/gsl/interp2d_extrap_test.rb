require 'test_helper'

class Interp2dExtrapTest < GSL::TestCase
  def setup
    omit 'GSL 2.6 2D extrapolation is required' unless gsl_version_at_least?(2, 6)
    @x = GSL::Vector.alloc((-4..4).map(&:to_f))
    @y = GSL::Vector.alloc((-3..3).map(&:to_f))
    z = []
    @x.each do |xi|
      @y.each do |yi|
        z << plane(xi, yi)
      end
    end
    @z = GSL::Vector.alloc(z)
    @interp = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, @x, @y, @z)
  end

  def plane(x, y)
    3.0 * x - 2.0 * y + 1.0
  end

  def fitted_plane
    z00 = @interp.eval(@x, @y, @z, 0.0, 0.0)
    z10 = @interp.eval(@x, @y, @z, 1.0, 0.0)
    z01 = @interp.eval(@x, @y, @z, 0.0, 1.0)
    lambda { |x, y| z00 + (z10 - z00) * x + (z01 - z00) * y }
  end

  def test_eval_extrap_matches_eval_inside_and_extends_the_plane
    predict = fitted_plane
    [0.0, 1.5, -2.0].each do |x|
      [-1.0, 0.5, 2.0].each do |y|
        assert_in_delta @interp.eval(@x, @y, @z, x, y),
                        @interp.eval_extrap(@x, @y, @z, x, y), 1e-12
        assert_in_delta @interp.eval_extrap(@x, @y, @z, x, y),
                        @interp.eval_extrap_e(@x, @y, @z, x, y), 1e-12
      end
    end

    assert_raise(GSL::ERROR::EDOM) { @interp.eval(@x, @y, @z, 9.0, 0.0) }
    assert_in_delta predict.call(9.0, -6.0), @interp.eval_extrap(@x, @y, @z, 9.0, -6.0), 1e-8
    assert_in_delta predict.call(9.0, -6.0), @interp.eval_extrap_e(@x, @y, @z, 9.0, -6.0), 1e-8
  end

  def test_spline2d_extrap
    omit 'GSL 2.7 spline2d extrapolation is required' unless gsl_version_at_least?(2, 7)

    spline = GSL::Spline2d.alloc(GSL::Interp2d::BILINEAR, @x.size, @y.size)
    spline.init(@x, @y, @z)
    predict = lambda do |x, y|
      z00 = spline.eval(0.0, 0.0)
      z10 = spline.eval(1.0, 0.0)
      z01 = spline.eval(0.0, 1.0)
      z00 + (z10 - z00) * x + (z01 - z00) * y
    end

    assert_in_delta spline.eval(1.25, -0.5), spline.eval_extrap(1.25, -0.5), 1e-12
    assert_in_delta spline.eval_extrap(1.25, -0.5), spline.eval_extrap_e(1.25, -0.5), 1e-12
    assert_raise(GSL::ERROR::EDOM) { spline.eval(8.0, 1.0) }
    assert_in_delta predict.call(8.0, -5.0), spline.eval_extrap(8.0, -5.0), 1e-8
    assert_in_delta predict.call(8.0, -5.0), spline.eval_extrap_e(8.0, -5.0), 1e-8
  end
end
