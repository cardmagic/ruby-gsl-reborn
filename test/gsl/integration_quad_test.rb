require 'test_helper'

class IntegrationQuadTest < GSL::TestCase
  def test_fixed_legendre_and_hermite
    omit 'GSL 2.4 fixed quadrature is required' unless gsl_version_at_least?(2, 4)

    f = GSL::Function.alloc { |x| x * x }
    table = GSL::Integration::Fixed.alloc(GSL::Integration::Fixed::LEGENDRE, 5, -1.0, 1.0)
    assert_equal 5, table.n
    assert_equal 5, table.nodes.size
    assert_equal 5, table.weights.size
    assert_in_delta 2.0, table.weights.sum, 1e-12
    assert_in_delta 2.0 / 3.0, table.integrate(f), 1e-12
    assert_in_delta 2.0 / 3.0, f.integration_fixed(table), 1e-12
    assert_in_delta 2.0 / 3.0, GSL::Integration.fixed(f, table), 1e-12

    named = GSL::Integration::Fixed.alloc(:legendre, 4, 0.0, 1.0, 0.0, 0.0)
    one = GSL::Function.alloc { |_x| 1.0 }
    assert_in_delta 1.0, named.integrate(one), 1e-12

    hermite = GSL::Integration::Fixed.alloc('hermite', 8, 0.0, 1.0, 0.0, 0.0)
    assert_in_delta Math.sqrt(Math::PI), hermite.integrate(one), 1e-10

    assert_raise(ArgumentError) { GSL::Integration::Fixed.alloc(:not_a_rule, 4, -1.0, 1.0) }
    assert_raise(ArgumentError) { GSL::Integration::Fixed.alloc(GSL::Integration::Fixed::LEGENDRE, 0, -1.0, 1.0) }
    assert_raise(TypeError) { table.integrate(proc { |x| x }) }
  end

  def test_romberg
    omit 'GSL 2.5 Romberg integration is required' unless gsl_version_at_least?(2, 5)

    f = GSL::Function.alloc { |x| Math.exp(x) }
    expected = Math::E - 1.0
    workspace = GSL::Integration::Romberg.alloc(16)
    assert_equal 16, workspace.n

    result, neval = f.integration_romberg(0.0, 1.0, 0.0, 1e-12, workspace)
    assert_in_delta expected, result, 1e-10
    assert_operator neval, :>, 0

    result, _neval = f.romberg(0.0, 1.0)
    assert_in_delta expected, result, 1e-8

    result, _neval = GSL::Integration.romberg(f, 0.0, 1.0, 0.0, 1e-12, workspace)
    assert_in_delta expected, result, 1e-10

    result, _neval = f.integration_romberg(0.0, 1.0, workspace)
    assert_in_delta expected, result, 1e-8

    assert_raise(ArgumentError) { f.integration_romberg(1.0, 0.0) }
    assert_raise(ArgumentError) { GSL::Integration::Romberg.alloc(0) }
    assert_raise(ArgumentError) { f.integration_romberg(0.0, 1.0, -1.0, 1e-8) }
    assert_raise(ArgumentError) { GSL::Integration.romberg }
  end

  def test_lebedev_sphere
    omit 'GSL 2.8 Lebedev quadrature is required' unless gsl_version_at_least?(2, 8)

    leb = GSL::Integration::Lebedev.alloc(14)
    assert_equal 14, leb.n
    %i[x y z theta phi weights].each do |name|
      assert_equal 14, leb.public_send(name).size
    end

    leb.n.times do |i|
      radius = leb.x[i] * leb.x[i] + leb.y[i] * leb.y[i] + leb.z[i] * leb.z[i]
      assert_in_delta 1.0, radius, 1e-12
    end
    assert_in_delta 1.0, leb.weights.sum, 1e-12

    area = leb.integrate { |_theta, _phi| 1.0 }
    assert_in_delta 4.0 * Math::PI, area, 1e-10

    dipole = leb.integrate { |theta, _phi| Math.cos(theta) }
    assert_in_delta 0.0, dipole, 1e-10

    assert_raise(GSL::ERROR::EDOM) { GSL::Integration::Lebedev.alloc(7) }
    assert_raise(ArgumentError) { leb.integrate }
  end

  def test_lebedev_failed_alloc_is_not_wrapped
    omit 'GSL 2.8 Lebedev quadrature is required' unless gsl_version_at_least?(2, 8)

    GSL.set_error_handler_off
    begin
      assert_raise(RuntimeError) { GSL::Integration::Lebedev.alloc(7) }
    ensure
      GSL.set_default_error_handler
    end
  end
end
