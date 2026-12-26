require 'test_helper'

# GSL 2.9 added gsl_sf_hyperg_1F1_renorm and gsl_sf_hyperg_1F1_renorm_e,
# the regularized confluent hypergeometric function
# 1F1(a, b, x) / Gamma(b). Regularizing by Gamma(b) removes the poles of
# 1F1 at nonpositive integer b, so the renormalized function stays finite
# where 1F1 itself raises. The bindings are registered only when the
# linked GSL is at least 2.9, so this file omits itself on older GSL.
class SfHyperg29Test < GSL::TestCase
  def setup
    omit 'hyperg_1F1_renorm and hyperg_1F1_renorm_e require GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_hyperg_1F1_renorm_is_hyperg_1F1_over_gamma
    [[1.0, 2.0, 0.5], [0.5, 3.0, -1.0], [2.0, 1.0, 1.5]].each do |a, b, x|
      renorm = GSL::Sf.hyperg_1F1_renorm(a, b, x)
      expected = GSL::Sf.hyperg_1F1(a, b, x) / GSL::Sf.gamma(b)
      assert_rel renorm, expected, 1e-12,
                 "hyperg_1F1_renorm(#{a}, #{b}, #{x})"
    end
  end

  def test_hyperg_1F1_renorm_at_zero
    [[1.0, 2.0], [0.5, 3.0]].each do |a, b|
      assert_rel GSL::Sf.hyperg_1F1_renorm(a, b, 0.0),
                 1.0 / GSL::Sf.gamma(b), 1e-15,
                 "hyperg_1F1_renorm(#{a}, #{b}, 0)"
    end
  end

  def test_hyperg_1F1_renorm_finite_at_poles_of_hyperg_1F1
    # 1F1 has poles at nonpositive integer b where it raises GSL_EDOM;
    # the regularized function stays finite. At b = 0 the renormalized
    # function reduces to x * e^x, so hyperg_1F1_renorm(1, 0, 1) = e.
    assert_rel GSL::Sf.hyperg_1F1_renorm(1.0, 0.0, 1.0),
               Math.exp(1.0), 1e-14, 'hyperg_1F1_renorm(1, 0, 1)'
    assert GSL::Sf.hyperg_1F1_renorm(0.5, -1.0, 1.0).finite?,
           'hyperg_1F1_renorm(0.5, -1, 1) should be finite'
    assert GSL::Sf.hyperg_1F1_renorm(1.0, -2.0, 0.5).finite?,
           'hyperg_1F1_renorm(1, -2, 0.5) should be finite'
    # The unregularized function raises exactly where the regularized
    # one is finite.
    assert_raise(GSL::ERROR::EDOM) { GSL::Sf.hyperg_1F1(1.0, 0.0, 1.0) }
  end

  def test_hyperg_1F1_renorm_e
    r = GSL::Sf.hyperg_1F1_renorm_e(1.0, 2.0, 0.5)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.hyperg_1F1_renorm(1.0, 2.0, 0.5), 1e-12,
               'hyperg_1F1_renorm_e(1, 2, 0.5).val'
    refute r.err < 0.0

    r0 = GSL::Sf.hyperg_1F1_renorm_e(1.0, 0.0, 1.0)
    assert_rel r0.val, Math.exp(1.0), 1e-14,
               'hyperg_1F1_renorm_e(1, 0, 1).val'
    refute r0.err < 0.0
  end

  def test_hyperg_1F1_renorm_accepts_integers
    assert_rel GSL::Sf.hyperg_1F1_renorm(1, 2, 0), 1.0, 1e-15,
               'hyperg_1F1_renorm(1, 2, 0) with integer arguments'
    r = GSL::Sf.hyperg_1F1_renorm_e(1, 2, 0)
    assert_rel r.val, 1.0, 1e-15,
               'hyperg_1F1_renorm_e(1, 2, 0).val with integer arguments'
  end

  def test_hyperg_1F1_renorm_errors
    # An unparseable String raises ArgumentError for a and b, exactly as
    # the existing hyperg_1F1 does; nil and a wrong-typed x raise
    # TypeError; wrong arity raises ArgumentError.
    assert_raise(ArgumentError) { GSL::Sf.hyperg_1F1_renorm('x', 2.0, 0.5) }
    assert_raise(TypeError) { GSL::Sf.hyperg_1F1_renorm_e(1.0, nil, 0.5) }
    assert_raise(TypeError) { GSL::Sf.hyperg_1F1_renorm(1.0, 2.0, 'x') }
    assert_raise(ArgumentError) { GSL::Sf.hyperg_1F1_renorm(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.hyperg_1F1_renorm_e(1.0, 2.0, 0.5, 0.1) }
  end
end