require 'test_helper'

class DisableDeprecatedTest < GSL::TestCase
  def test_expm1_matches_libm
    {
      0.0 => 0.0,
      1e-10 => 1.000000000050000000002e-10,
      -1e-10 => -9.999999999500000000017e-11,
      0.1 => 0.1051709180756476248117078264902,
      -0.1 => -0.09516258196404042683575094055356,
      10.0 => 22025.465794806716516957900645284,
      -10.0 => -0.99995460007023751514846440848444
    }.each do |x, expected|
      assert_rel GSL.expm1(x), expected, 1e-15, "GSL.expm1(#{x})"
    end
  end

  def test_expm1_overflow_is_infinite
    y = GSL.expm1(1000.0)
    assert GSL.isinf?(y), "GSL.expm1(1000) = #{y}"
    assert y.positive?
  end

  def test_legendre_array_size
    assert_equal 8, GSL::Sf.legendre_array_size(10, 3)
    assert_equal 1, GSL::Sf::Legendre.array_size(4, 4)
    assert_equal 0, GSL::Sf.legendre_array_size(2, 3)
  end

  def test_legendre_plm_array_matches_scalar
    lmax = 6
    m = 2
    x = 0.3
    values = GSL::Sf.legendre_Plm_array(lmax, m, x)
    assert_equal lmax - m + 1, values.size
    (m..lmax).each do |l|
      assert_rel values[l - m], GSL::Sf.legendre_Plm(l, m, x), 1e-12,
                 "Plm_array l=#{l} m=#{m}"
    end
  end

  def test_legendre_sphplm_array_matches_scalar
    lmax = 6
    m = 2
    x = 0.3
    values = GSL::Sf::Legendre.sphPlm_array(lmax, m, x)
    assert_equal lmax - m + 1, values.size
    (m..lmax).each do |l|
      assert_rel values[l - m], GSL::Sf.legendre_sphPlm(l, m, x), 1e-12,
                 "sphPlm_array l=#{l} m=#{m}"
    end
  end

  def test_log_1plusx_matches_reference
    {
      1.0e-10 => [9.999999999500000000e-11, -4.999999999666666667e-21],
      0.1 => [0.09531017980432486004, -0.004689820195675139956],
      1.0 => [GSL::M_LN2, GSL::M_LN2 - 1.0],
      -0.99 => [-4.605170185988091368, -3.615170185988091368]
    }.each do |x, (log1p, log1p_mx)|
      assert_rel GSL::Sf.log_1plusx(x), log1p, 1e-12, "log_1plusx(#{x})"
      result, = GSL::Sf.log_1plusx_e(x)
      assert_rel result.val, log1p, 1e-12, "log_1plusx_e(#{x})"
      assert_rel GSL::Sf.log_1plusx_mx(x), log1p_mx, 1e-12, "log_1plusx_mx(#{x})"
      mx, = GSL::Sf.log_1plusx_mx_e(x)
      assert_rel mx.val, log1p_mx, 1e-12, "log_1plusx_mx_e(#{x})"
    end
  end

  def test_diff_central_reports_a_bound
    f = GSL::Function.alloc { |x| Math.exp(x) }
    result, abserr, = f.diff_central(1.0)
    assert_abs result, Math.exp(1.0), abserr, 'central diff of exp at 1'
  end

  def test_complex_householder_hm_and_mh
    tau = GSL::Complex.alloc(0.5, -0.25)
    v = GSL::Vector::Complex.alloc(2)
    v[0] = GSL::Complex.alloc(1.0, 0.0)
    v[1] = GSL::Complex.alloc(0.3, -0.4)

    hm = GSL::Matrix::Complex.alloc(2, 2)
    hm[0, 0] = GSL::Complex.alloc(1.0, 0.5)
    hm[0, 1] = GSL::Complex.alloc(2.0, 0.0)
    hm[1, 0] = GSL::Complex.alloc(0.25, 0.0)
    hm[1, 1] = GSL::Complex.alloc(3.0, -1.0)
    mh = hm.clone

    GSL::Linalg::Complex.householder_hm(tau, v, hm)
    GSL::Linalg::Complex.householder_mh(tau, v, mh)

    expected_hm = [
      [0.3125, 0.46875],
      [0.125, 0.375],
      [0.03125, 0.265625],
      [2.5875, -0.1375]
    ]
    expected_mh = [
      [0.275, 1.05],
      [1.5625, -0.125],
      [0.25, 0.9375],
      [2.625, -0.71875]
    ]
    assert_householder hm, expected_hm, 'hm'
    assert_householder mh, expected_mh, 'mh'
    assert_abs v[0].real, 1.0, 0.0, 'v[0].real restored'
    assert_abs v[0].imag, 0.0, 0.0, 'v[0].imag restored'
    assert_abs v[1].real, 0.3, 1e-15, 'v[1].real unchanged'
    assert_abs v[1].imag, -0.4, 1e-15, 'v[1].imag unchanged'
  end

  def assert_householder(matrix, expected, label)
    expected.each_with_index do |(re, im), k|
      i = k / 2
      j = k % 2
      z = matrix[i, j]
      assert_abs z.real, re, 1e-12, "#{label}[#{i},#{j}].real"
      assert_abs z.imag, im, 1e-12, "#{label}[#{i},#{j}].imag"
    end
  end
end
